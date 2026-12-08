// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_SIMPLE_DATABASE_PLUGIN_HXX
#define MPD_SIMPLE_DATABASE_PLUGIN_HXX

#include "ExportedSong.hxx"
#include "db/Interface.hxx"
#include "db/Ptr.hxx"
#include "event/CoarseTimerEvent.hxx"
#include "event/InjectEvent.hxx"
#include "fs/AllocatedPath.hxx"
#include "util/Manual.hxx"
#include "config.h"

#include <cassert>
#include <atomic>

struct ConfigBlock;
struct Directory;
struct DatabasePlugin;
class EventLoop;
class DatabaseListener;
class PrefixedLightSong;

class SimpleDatabase : public Database {
	const AllocatedPath path;
	std::string path_utf8;

	/**
	 * The path where cache files for Mount() are located.
	 */
	const AllocatedPath cache_path;

	Directory *root;

	std::chrono::system_clock::time_point mtime;

	/**
	 * A buffer for GetSong() when prefixing the #LightSong
	 * instance from a mounted #Database.
	 */
	mutable PrefixedLightSong *prefixed_light_song = nullptr;

	/**
	 * A buffer for GetSong().
	 */
	mutable Manual<ExportedSong> exported_song;

#ifndef NDEBUG
	mutable unsigned borrowed_song_count;
#endif

#ifdef ENABLE_ZLIB
	const bool compress;
#endif

	const bool hide_playlist_targets;

	/**
	 * If true, the database is not loaded into memory at
	 * startup.  Instead, it is loaded on the first access
	 * (e.g. a client request).  After an idle timeout, it may
	 * be unloaded again to free memory.
	 *
	 * This conserves significant memory when MPD is running
	 * but no client is actively browsing the database.
	 */
	const bool low_memory;

	/**
	 * If true, the database was loaded into memory.
	 *
	 * Atomic because the update thread sets it after #Walk() populates the
	 * tree, while the main thread reads it in #LoadIfNeeded() and
	 * #Unload().
	 */
	mutable std::atomic<bool> loaded{false};

	/**
	 * The idle timeout in seconds after which the database is
	 * unloaded in low_memory mode.  Zero means never unload.
	 */
	const unsigned idle_unload_timeout;

	/**
	 * A timer that unloads the database after an idle period.
	 * Only created in low_memory mode with a non-zero timeout.
	 */
	std::unique_ptr<CoarseTimerEvent> idle_unload_timer;

	/**
	 * Moves a #TouchAccess() call onto the thread which runs
	 * #idle_unload_timer.  Created together with it, because
	 * #CoarseTimerEvent may not be scheduled from another thread.
	 */
	std::unique_ptr<InjectEvent> idle_unload_touch;

	/**
	 * Non-zero while a database update is in progress on the
	 * update thread.  Prevents Unload() from destroying the
	 * directory tree while the update thread is accessing it.
	 * Set/cleared by UpdateService via SetUpdating().
	 */
	std::atomic<bool> updating{false};

	/**
	 * Called when the idle unload timer expires.
	 */
	void OnIdleUnload() noexcept {
		if (!updating.load(std::memory_order_relaxed)) {
			/* #updating is per instance while db_mutex is global:
			   updating a mount sets the flag on the mounted
			   database (UpdateService::StartThread), not on this
			   root instance whose timer this is, and the update
			   thread takes db_mutex while walking the tree
			   (db/update/Walk.cxx).  Unload() without the lock
			   could therefore free a tree being walked. */
			UnloadLocked();
		} else if (idle_unload_timer) {
			/* During an update the timer may expire;
			   reschedule it so it fires again after
			   the update completes rather than letting
			   it go dead and leaving the database
			   loaded forever. */
			idle_unload_timer->Schedule(
				std::chrono::seconds(idle_unload_timeout));
		}
	}

	/**
	 * Called on every database access to reset the idle
	 * unload timer.  No-op during an update (the timer
	 * would be irrelevant).
	 *
	 * This is called on whichever thread served the last
	 * request (a client command, or the update thread),
	 * while #CoarseTimerEvent requires all of its methods
	 * to be called from the thread running its
	 * #EventLoop.  Therefore the reschedule is not done
	 * here but injected into the main loop.
	 */
	void TouchAccess() noexcept {
		if (idle_unload_touch != nullptr &&
		    !updating.load(std::memory_order_relaxed)) {
			idle_unload_touch->Schedule();
		}
	}

	/* #InjectEvent callback: reschedule #idle_unload_timer
	   from the thread which owns it.  #updating is checked
	   again here because an update may have started while
	   the injection was in flight. */
	void OnTouchAccess() noexcept {
		if (idle_unload_timer != nullptr &&
		    !updating.load(std::memory_order_relaxed)) {
			idle_unload_timer->Schedule(
				std::chrono::seconds(idle_unload_timeout));
		}
	}

public:
	SimpleDatabase(const ConfigBlock &block,
		       EventLoop &main_event_loop);
	SimpleDatabase(AllocatedPath &&_path, bool _compress,
		       bool _hide_playlist_targets) noexcept;

	/**
	 * Frees the directory tree.  #Unload() deliberately keeps a
	 * valid empty root alive (some callers use #GetRoot() without
	 * loading first), so this is where the last one is freed.
	 */
	~SimpleDatabase() noexcept override;

	static DatabasePtr Create(EventLoop &main_event_loop,
				  EventLoop &io_event_loop,
				  DatabaseListener &listener,
				  const ConfigBlock &block);

	[[gnu::pure]]
	Directory &GetRoot() noexcept {
		assert(root != NULL);

		return *root;
	}

	/**
	 * Is the database loaded into memory?
	 */
	bool IsLoaded() const noexcept {
		return loaded.load(std::memory_order_acquire);
	}

	/**
	 * Mark the database as loaded.  Called after the tree has
	 * been populated (e.g. by #Walk() during an update) so that
	 * #LoadIfNeeded() does not re-read the file on top of an
	 * already-populated tree.
	 *
	 * May be called from any thread that holds #db_mutex or from
	 * the thread which runs this instance's #EventLoop.
	 */
	void MarkLoaded() noexcept {
		loaded.store(true, std::memory_order_release);
	}

	/**
	 * Set or clear the "update in progress" flag.  When set,
	 * Unload() is a no-op, to avoid destroying the directory
	 * tree while the update thread is accessing it.
	 *
	 * Must be called from the main thread.
	 */
	void SetUpdating(bool flag) noexcept {
		updating.store(flag, std::memory_order_release);
	}

	/**
	 * Is a database update currently in progress?
	 */
	bool IsUpdating() const noexcept {
		return updating.load(std::memory_order_acquire);
	}

	/**
	 * Ensure the database is loaded into memory.  If
	 * #low_memory is true and it hasn't been loaded yet (or
	 * has been unloaded), this triggers a load from disk.
	 *
	 * Call this at the beginning of every method that
	 * accesses the song/directory tree.
	 *
	 * Must be called from the thread which runs the #EventLoop of this
	 * instance and while db_mutex is NOT held: the tree it may have to
	 * discard after a failed load is reachable by the update thread under
	 * that lock, and it can not be wrapped in the lock from the outside
	 * either, because #db_load_internal() takes it itself and it is not
	 * recursive.
	 */
	void LoadIfNeeded() const;

	/**
	 * Unload the database from memory.  The on-disk file
	 * is preserved and will be reloaded on the next access.
	 *
	 * Has no effect if the database is not loaded or if
	 * #low_memory is false.
	 *
	 * The caller must either hold db_mutex or know for certain
	 * that no other thread is inside the tree; #UnloadLocked() is
	 * the form to use when that is not known.
	 */
	void Unload() noexcept;

	/**
	 * Unload the database, excluding concurrent database access
	 * through db_mutex.
	 */
	void UnloadLocked() noexcept;

	bool HasCache() const noexcept {
		return !cache_path.IsNull();
	}

	void Save();

	/**
	 * Returns true if there is a valid database file on the disk.
	 */
	bool FileExists() const {
		return mtime >= std::chrono::system_clock::time_point(std::chrono::system_clock::duration::zero());
	}

	/**
	 * @param db the #Database to be mounted; must be "open"; on
	 * success, this object gains ownership of the given #Database
	 */
	[[gnu::nonnull]]
	void Mount(const char *uri, DatabasePtr db);

	/**
	 * Throws #std::runtime_error on error.
	 *
	 * @return false if the mounted database needs to be updated
	 */
	[[gnu::nonnull]]
	bool Mount(const char *local_uri, const char *storage_uri);

	/**
	 * Remove the mount point and destroy the mounted database.
	 *
	 * Takes db_mutex itself and keeps it held while the mounted
	 * #Database is closed and destroyed.
	 *
	 * @return false if there is no mount point at this URI
	 */
	[[gnu::nonnull]]
	bool Unmount(const char *uri) noexcept;

	/* virtual methods from class Database */
	void Open() override;
	void Close() noexcept override;

	const LightSong *GetSong(std::string_view uri_utf8) const override;
	void ReturnSong(const LightSong *song) const noexcept override;

	void Visit(const DatabaseSelection &selection,
		   VisitDirectory visit_directory,
		   VisitSong visit_song,
		   VisitPlaylist visit_playlist) const override;

	RecursiveMap<std::string> CollectUniqueTags(const DatabaseSelection &selection,
						    std::span<const TagType> tag_types) const override;

	DatabaseStats GetStats(const DatabaseSelection &selection) const override;

	std::chrono::system_clock::time_point GetUpdateStamp() const noexcept override {
		return mtime;
	}

private:
	void Configure(const ConfigBlock &block);

	void Check() const;

	/**
	 * Throws #std::runtime_error on error.
	 */
	void Load();
};

extern const DatabasePlugin simple_db_plugin;

#endif
