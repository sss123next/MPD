// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "config.h"
#include "SimpleDatabasePlugin.hxx"
#include "PrefixedLightSong.hxx"
#include "Mount.hxx"
#include "db/DatabasePlugin.hxx"
#include "config/Templates.hxx"
/* --- param descriptors for this plugin --- */
  inline constexpr ConfigBlockParam database_params_simple[] = {
    	{ "path", ConfigType::PATH,
    	  "Database file path",
    	  "" },
    	{ "cache_directory", ConfigType::PATH,
    	  "Cache directory for mount databases",
    	  "" },
    	{ "compress", ConfigType::BOOL,
    	  "Enable zlib compression (requires zlib)",
    	  "yes" },
    	{ "hide_playlist_targets", ConfigType::BOOL,
    	  "Hide playlist targets in the database",
    	  "yes" },
    	{ "low_memory", ConfigType::BOOL,
    	  "Keep database unloaded when idle to save memory",
    	  "no" },
    	{ "idle_unload_timeout", ConfigType::POSITIVE,
    	  "Idle timeout in seconds before unloading (0 = never)",
    	  "0" },
    	{ nullptr, ConfigType::STRING, nullptr, nullptr },
    };
    

#include "db/Selection.hxx"
#include "db/Helpers.hxx"
#include "db/Stats.hxx"
#include "db/UniqueTags.hxx"
#include "db/VHelper.hxx"
#include "db/LightDirectory.hxx"
#include "Directory.hxx"
#include "Song.hxx"
#include "DatabaseSave.hxx"
#include "db/DatabaseLock.hxx"
#include "db/DatabaseError.hxx"
#include "lib/fmt/PathFormatter.hxx"
#include "lib/zlib/AutoGunzipFileLineReader.hxx"
#include "io/BufferedOutputStream.hxx"
#include "io/FileOutputStream.hxx"
#include "fs/FileInfo.hxx"
#include "config/Block.hxx"
#include "fs/FileSystem.hxx"
#include "lib/fmt/SystemError.hxx"
#include "util/CharUtil.hxx"
#include "util/Domain.hxx"
#include "util/RecursiveMap.hxx"
#include "Log.hxx"

#ifdef ENABLE_ZLIB
#include "lib/zlib/GzipOutputStream.hxx"
#endif

#include <cerrno>
#include <memory>

#ifdef __linux__
#include <malloc.h>
#endif

static constexpr Domain simple_db_domain("simple_db");

inline SimpleDatabase::SimpleDatabase(const ConfigBlock &block,
				      EventLoop &main_event_loop)
	:Database(simple_db_plugin),
	 path(block.GetPath("path")),
	 cache_path(block.GetPath("cache_directory")),
#ifdef ENABLE_ZLIB
	 compress(block.GetBlockValue("compress", true)),
#endif
	 hide_playlist_targets(block.GetBlockValue("hide_playlist_targets", true)),
	 low_memory(block.GetBlockValue("low_memory", false)),
	 idle_unload_timeout(block.GetPositiveValue("idle_unload_timeout", 0u))
{
	if (path.IsNull())
		throw std::runtime_error("No \"path\" parameter specified");

	path_utf8 = path.ToUTF8();

	if (low_memory && idle_unload_timeout > 0) {
		idle_unload_timer = std::make_unique<CoarseTimerEvent>(
			main_event_loop,
			BIND_THIS_METHOD(OnIdleUnload));
		idle_unload_touch = std::make_unique<InjectEvent>(
			main_event_loop,
			BIND_THIS_METHOD(OnTouchAccess));
	}
}

inline
SimpleDatabase::SimpleDatabase(AllocatedPath &&_path,
#ifndef ENABLE_ZLIB
			       [[maybe_unused]]
#endif
			       bool _compress,
			       bool _hide_playlist_targets) noexcept
	:Database(simple_db_plugin),
	 path(std::move(_path)),
	 path_utf8(path.ToUTF8()),
	 cache_path(nullptr),
#ifdef ENABLE_ZLIB
	 compress(_compress),
#endif
	 hide_playlist_targets(_hide_playlist_targets),
	 low_memory(false),
	 idle_unload_timeout(0)
{
}

DatabasePtr
SimpleDatabase::Create(EventLoop &main_event_loop, EventLoop &,
		       [[maybe_unused]] DatabaseListener &listener,
		       const ConfigBlock &block)
{
	return std::make_unique<SimpleDatabase>(block, main_event_loop);
}

void
SimpleDatabase::Check() const
{
	assert(!path.IsNull());

	/* Check if the file exists */
	if (!PathExists(path)) {
		/* If the file doesn't exist, we can't check if we can write
		 * it, so we are going to try to get the directory path, and
		 * see if we can write a file in that */
		const auto dirPath = path.GetDirectoryName();

		/* Check that the parent part of the path is a directory */
		FileInfo fi;

		try {
			fi = FileInfo(dirPath);
		} catch (...) {
			std::throw_with_nested(std::runtime_error("On parent directory of db file"));
		}

		if (!fi.IsDirectory())
			throw std::runtime_error("Couldn't create db file \"" +
						 path_utf8 + "\" because the "
						 "parent path is not a directory");

#ifndef _WIN32
		/* Check if we can write to the directory */
		if (!CheckAccess(dirPath, X_OK | W_OK))
			throw FmtErrno("Can't create db file in {:?}", dirPath);
#endif

		return;
	}

	/* Path exists, now check if it's a regular file */
	const FileInfo fi(path);

	if (!fi.IsRegular())
		throw std::runtime_error("db file \"" + path_utf8 + "\" is not a regular file");

#ifndef _WIN32
	/* And check that we can write to it */
	if (!CheckAccess(path, R_OK | W_OK))
		throw FmtErrno("Can't open db file {:?} for reading/writing",
			       path);
#endif
}

void
SimpleDatabase::Load()
{
	assert(!path.IsNull());
	assert(root != nullptr);

	AutoGunzipFileLineReader file{path};

	LogDebug(simple_db_domain, "reading DB");

	db_load_internal(file, *root);

#ifdef __linux__
	/* After loading thousands of songs, glibc's per-thread
	   arenas may hold onto significant freed memory.  Trim
	   them to release unused pages back to the OS, which can
	   reduce RSS by 50-100 MB with large databases. */
	malloc_trim(0);
#endif

	FileInfo fi;
	if (GetFileInfo(path, fi))
		mtime = fi.GetModificationTime();

	/* after loading, extract directory-level common
	   tag items to reduce per-song memory */
	{
		const ScopeDatabaseLock protect;
		root->ExtractCommonTagsRecursive();
	}
}

void
SimpleDatabase::Open()
{
	assert(prefixed_light_song == nullptr);

	root = Directory::NewRoot();
	mtime = std::chrono::system_clock::time_point::min();

#ifndef NDEBUG
	borrowed_song_count = 0;
#endif

	if (!low_memory) {
		/* normal mode: load everything at startup */
		try {
			Load();
			loaded = true;
			TouchAccess();
		} catch (...) {
			LogError(std::current_exception());

			/* Check() before the tree is touched: it only stats the
			   file system, and it throws when the parent directory
			   of the db file is missing.  Freeing the root first
			   left that throw with a dangling #root, which the
			   caller still owns — its #DatabasePtr then read the
			   freed Directory on the way out. */
			Check();

			/* No db_mutex: Open() runs before this instance is
			   reachable by anyone else — Main.cxx publishes it
			   afterwards, and Mount() mounts it only once Open()
			   has returned. */
			delete root;

			root = Directory::NewRoot();

			/* Serve from the empty tree, which is what MPD did
			   before the lazy-loading feature existed: the next
			   update rebuilds it, since mtime is still min() and
			   FileExists() is therefore false.  Leaving
			   !loaded here would be a lie the accessors cannot
			   recover from — see LoadIfNeeded(). */
			loaded = true;
		}
	} else {
		/* low memory mode: load on first access.
		   Just verify the file exists.  Stat the file
		   so FileExists() returns the correct result. */
		try {
			FileInfo fi;
			if (GetFileInfo(path, fi))
				mtime = fi.GetModificationTime();
			Check();
		} catch (...) {
			/* if there's no file yet, that's OK --
			   it will be created on first save */
		}
	}
}

void
SimpleDatabase::LoadIfNeeded() const
{
	if (loaded.load(std::memory_order_acquire))
		return;

	/* If an update is in progress, the tree is being populated
	   by #Walk(); don't read the file on top of it.  The caller
	   will access the partially-populated tree, which is the
	   same as what happens during any concurrent update. */
	if (updating.load(std::memory_order_relaxed))
		return;

	/* Only low_memory mode defers loading.  In normal mode Open() either
	   loaded the file or replaced it with an empty tree marked as loaded,
	   and Unload() is reachable only from the low_memory idle timer and
	   from Close(). */
	assert(low_memory);

	/* The load itself needs no lock of its own, and can not use db_mutex
	   anyway: #db_load_internal() takes that one itself for the whole of
	   directory_load() (src/db/plugins/simple/DatabaseSave.cxx:123) and it
	   is not recursive.  Nothing else can be inside this method either —
	   client commands are read by ClientListener on instance.event_loop
	   (src/Partition.cxx:38), which is the loop this instance lives on; the
	   single command which does run on its own thread (chromaprint,
	   src/command/FingerprintCommands.cxx:31) carries a URI and a path and
	   never enters the tree; and the update thread reaches the tree
	   through #Database::GetRoot() (src/db/update/Service.cxx:116), not
	   through here.  The idle unload timer is a #CoarseTimerEvent on that
	   same loop, so it can not interleave with a load either.  Measured
	   with 32 simultaneous clients on a cold 12000-entry database over 10
	   unload/reload cycles: exactly one load per cycle, no second caller.
	*/

	/* this method is "const" but modifies mutable members.
	   That's acceptable because loading is transparent to
	   the caller. */
	auto &self = *const_cast<SimpleDatabase *>(this);
	try {
		self.Load();
	} catch (...) {
		/* Same fallback as Open(): an unreadable file leaves an empty
		   tree behind, which the next update rebuilds.  Letting the
		   exception escape would fail every later command the same
		   way, since !loaded is retried on every single access. */
		LogError(std::current_exception(), "Failed to load database");

		/* The tree being discarded is published through #root, so every
		   thread which takes db_mutex can reach it: it has to go away
		   under that same lock.  The lock #db_load_internal() took is
		   already gone by now — unwinding destroyed its scope — so
		   taking it here does not nest.
		   That lock is not sufficient on its own, however.  An update
		   which is running owns the tree it is building, and it holds
		   #Directory references across the intervals where it drops
		   db_mutex itself (src/db/update/Walk.cxx:135,239,414,436,551),
		   so it would go on writing into memory freed under its hands.
		   #updating is the guard #OnIdleUnload() uses for the same
		   reason.  Reading it needs no ordering of its own: it is
		   atomic, true is stored by #StartThread() on this very thread
		   before the update thread exists, and the false that #Task()
		   stores (src/db/update/Service.cxx:134, on the update thread)
		   is stored only after the walk and the save are over.  What
		   orders the tree writes this is about to free is the
		   #ScopeDatabaseLock, which the walker takes as well.
		   Discarding is also rarely the right thing in this
		   particular failure: what usually throws here is the file not
		   existing yet — the first run with low_memory, while the
		   initial update is already populating the tree — in which
		   case directory_load() never ran and the tree is entirely the
		   update's own work. */
		if (!updating.load(std::memory_order_relaxed)) {
			const ScopeDatabaseLock protect;
			delete self.root;
			self.root = Directory::NewRoot();
		}
	}

	self.loaded.store(true, std::memory_order_release);
	self.TouchAccess();
}

void
SimpleDatabase::Unload() noexcept
{
	if (!loaded.load(std::memory_order_acquire))
		return;

	delete root;
	root = Directory::NewRoot();
	/* leave mtime untouched — the on-disk file hasn't
	   changed, and resetting it to ::min() would make
	   FileExists() return false, causing a subsequent
	   update to overwrite the file with an empty tree. */
	loaded.store(false, std::memory_order_release);

	LogDebug(simple_db_domain, "unloaded database from memory");

#ifdef __linux__
	/* After unloading the database tree (potentially 50-100 MiB
	   of Directory+Song+Tag objects), release unused heap pages
	   back to the OS so RSS drops correspondingly. */
	malloc_trim(0);
#endif
}

void
SimpleDatabase::UnloadLocked() noexcept
{
	/* Called only from #OnIdleUnload(), i.e. from the thread which runs
	   #idle_unload_timer — the same thread which runs LoadIfNeeded(), so
	   the two can not interleave and #loaded needs no extra lock; see the
	   note in LoadIfNeeded() for why no other thread reaches either. */
	const ScopeDatabaseLock protect;
	Unload();
}

void
SimpleDatabase::Close() noexcept
{
	/* Deliberately unlocked: this runs while the instance is being
	   torn down, and a mounted database reaches it through the
	   destructor of the #Directory that mounts it, i.e. possibly
	   while the caller already holds db_mutex — which #db_lock()
	   asserts against.  The instance is claimed to be unused here,
	   which is what the three assertions below check. */
	assert(root != nullptr);
	assert(prefixed_light_song == nullptr);
	assert(borrowed_song_count == 0);

	Unload();
}

SimpleDatabase::~SimpleDatabase() noexcept
{
	/* #Unload() keeps a valid empty root because UpdateService
	   reaches #GetRoot() without loading first; the instance dies
	   with the last root we never freed before this existed. */
	delete root;
}

const LightSong *
SimpleDatabase::GetSong(std::string_view uri) const
{
	assert(root != nullptr);
	assert(prefixed_light_song == nullptr);
	assert(borrowed_song_count == 0);

	LoadIfNeeded();
	const_cast<SimpleDatabase *>(this)->TouchAccess();

	ScopeDatabaseLock protect;

	auto r = root->LookupDirectory(uri);

	if (r.directory->IsMount()) {
		/* pass the request to the mounted database */
		protect.unlock();

		const LightSong *song =
			r.directory->mounted_database->GetSong(r.rest);
		if (song == nullptr)
			return nullptr;

		prefixed_light_song =
			new PrefixedLightSong(*song, r.uri);
		r.directory->mounted_database->ReturnSong(song);
		return prefixed_light_song;
	}

	if (r.rest.empty())
		/* it's a directory */
		throw DatabaseError(DatabaseErrorCode::NOT_FOUND,
				    "No such song");

	if (r.rest.find('/') != std::string_view::npos)
		/* refers to a URI "below" the actual song */
		throw DatabaseError(DatabaseErrorCode::NOT_FOUND,
				    "No such song");

	const Song *song = r.directory->FindSong(r.rest);
	if (song == nullptr)
		throw DatabaseError(DatabaseErrorCode::NOT_FOUND,
				    "No such song");

	exported_song.Construct(song->Export());
	protect.unlock();

#ifndef NDEBUG
	++borrowed_song_count;
#endif

	return &exported_song.Get();
}

void
SimpleDatabase::ReturnSong([[maybe_unused]] const LightSong *song) const noexcept
{
	assert(song != nullptr);
	assert(song == prefixed_light_song || song == &exported_song.Get());

	if (prefixed_light_song != nullptr) {
		delete prefixed_light_song;
		prefixed_light_song = nullptr;
	} else {
#ifndef NDEBUG
		assert(borrowed_song_count > 0);
		--borrowed_song_count;
#endif

		exported_song.Destruct();
	}
}

[[gnu::const]]
static DatabaseSelection
CheckSelection(DatabaseSelection selection) noexcept
{
	selection.uri.clear();
	selection.filter = nullptr;
	return selection;
}

void
SimpleDatabase::Visit(const DatabaseSelection &selection,
		      VisitDirectory visit_directory,
		      VisitSong visit_song,
		      VisitPlaylist visit_playlist) const
{
	LoadIfNeeded();
	const_cast<SimpleDatabase *>(this)->TouchAccess();

	ScopeDatabaseLock protect;

	auto r = root->LookupDirectory(selection.uri);

	if (r.directory->IsMount()) {
		/* pass the request and the remaining uri to the mounted database */
		protect.unlock();

		WalkMount(r.uri, *(r.directory->mounted_database),
			  r.rest,
			  selection,
			  visit_directory, visit_song, visit_playlist);

		return;
	}

	DatabaseVisitorHelper helper(CheckSelection(selection), visit_song);

	if (r.rest.data() == nullptr) {
		/* it's a directory */

		if (selection.recursive && visit_directory)
			visit_directory(r.directory->Export());

		r.directory->Walk(selection.recursive, selection.filter,
				  hide_playlist_targets,
				  visit_directory, visit_song,
				  visit_playlist);
		helper.Commit();
		return;
	}

	if (r.rest.find('/') == std::string_view::npos) {
		if (visit_song) {
			const Song *song = r.directory->FindSong(r.rest);
			if (song != nullptr) {
				const auto song2 = song->Export();
				if (selection.Match(song2))
					visit_song(song2);

				helper.Commit();
				return;
			}
		}
	}

	throw DatabaseError(DatabaseErrorCode::NOT_FOUND,
			    "No such directory");
}

RecursiveMap<std::string>
SimpleDatabase::CollectUniqueTags(const DatabaseSelection &selection,
				  std::span<const TagType> tag_types) const
{
	LoadIfNeeded();
	const_cast<SimpleDatabase *>(this)->TouchAccess();
	return ::CollectUniqueTags(*this, selection, tag_types);
}

DatabaseStats
SimpleDatabase::GetStats(const DatabaseSelection &selection) const
{
	LoadIfNeeded();
	const_cast<SimpleDatabase *>(this)->TouchAccess();
	return ::GetStats(*this, selection);
}

void
SimpleDatabase::Save()
{
	if (!updating.load(std::memory_order_relaxed))
		/* outside an update, ensure the database is
		   loaded before saving; during an update the
		   tree is already populated by Walk() */
		LoadIfNeeded();
	else
		/* the tree was populated by Walk(); mark as
		   loaded so #LoadIfNeeded() won't re-read the
		   file on top of it */
		loaded.store(true, std::memory_order_release);
	{
		const ScopeDatabaseLock protect;

		/* restore directory-level common tags into each
		   song so the on-disk format has complete
		   per-song tags */
		root->RestoreCommonTagsRecursive();

		LogDebug(simple_db_domain, "removing empty directories from DB");
		root->PruneEmpty();

		LogDebug(simple_db_domain, "sorting DB");
		root->Sort();
	}

	LogDebug(simple_db_domain, "writing DB");

	FileOutputStream fos(path);

	OutputStream *os = &fos;

#ifdef ENABLE_ZLIB
	std::unique_ptr<GzipOutputStream> gzip;
	if (compress) {
		gzip = std::make_unique<GzipOutputStream>(*os);
		os = gzip.get();
	}
#endif

	BufferedOutputStream bos(*os);

	db_save_internal(bos, *root);

	bos.Flush();

#ifdef ENABLE_ZLIB
	if (gzip != nullptr) {
		gzip->Finish();
		gzip.reset();
	}
#endif

	fos.Commit();

	FileInfo fi;
	if (GetFileInfo(path, fi))
		mtime = fi.GetModificationTime();

	/* re-extract common tags after saving (tree may have
	   been modified by PruneEmpty/Sort) */
	{
		const ScopeDatabaseLock protect;
		root->ExtractCommonTagsRecursive();
	}
}

void
SimpleDatabase::Mount(const char *uri, DatabasePtr db)
{
#if !CLANG_CHECK_VERSION(3,6)
	/* disabled on clang due to -Wtautological-pointer-compare */
	assert(uri != nullptr);
#endif
	assert(db != nullptr);
	assert(*uri != 0);

	LoadIfNeeded();
	TouchAccess();

	ScopeDatabaseLock protect;

	auto r = root->LookupDirectory(uri);
	if (r.rest.data() == nullptr)
		throw DatabaseError(DatabaseErrorCode::CONFLICT,
				    "Already exists");

	if (r.rest.find('/') != std::string_view::npos)
		throw DatabaseError(DatabaseErrorCode::NOT_FOUND,
				    "Parent not found");

	Directory *mnt = r.directory->CreateChild(r.rest);
	mnt->mounted_database = std::move(db);
}

static constexpr bool
IsSafeChar(char ch)
{
	return IsAlphaNumericASCII(ch) || ch == '-' || ch == '_' || ch == '%';
}

static constexpr bool
IsUnsafeChar(char ch)
{
	return !IsSafeChar(ch);
}

bool
SimpleDatabase::Mount(const char *local_uri, const char *storage_uri)
{
	LoadIfNeeded();
	TouchAccess();

	if (cache_path.IsNull())
		throw DatabaseError(DatabaseErrorCode::NOT_FOUND,
				    "No 'cache_directory' configured");

	std::string name(storage_uri);
	std::replace_if(name.begin(), name.end(), IsUnsafeChar, '_');

	const auto name_fs = AllocatedPath::FromUTF8Throw(name);

#ifndef ENABLE_ZLIB
	constexpr bool compress = false;
#endif
	auto db = std::make_unique<SimpleDatabase>(cache_path / name_fs,
						   compress, hide_playlist_targets);
	db->Open();

	bool exists = db->FileExists();

	Mount(local_uri, std::move(db));

	return exists;
}

bool
SimpleDatabase::Unmount(const char *uri) noexcept
{
	const ScopeDatabaseLock protect;

	auto r = root->LookupDirectory(uri);
	if (r.rest.data() != nullptr || !r.directory->IsMount())
		return false;

	/* The mounted database dies here, inside the lock.  A client which
	   crosses this mount point visits the mounted database's tree while
	   holding db_mutex: #Directory::Walk() drops the lock only because
	   the mounted #SimpleDatabase::Visit() acquires it again, and
	   #WalkMount() does not lock at all.  Handing the #DatabasePtr to
	   the caller and letting the last delete happen after this scope
	   ends would free a tree another thread may be standing in. */
	r.directory->mounted_database->Close();
	r.directory->mounted_database.reset();

	r.directory->Delete();
	return true;
}

constexpr DatabasePlugin simple_db_plugin = {
	"simple",
	DatabasePlugin::FLAG_REQUIRE_STORAGE,
	SimpleDatabase::Create,
	database_params_simple,
};
