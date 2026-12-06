// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_PLAYLIST_VECTOR_HXX
#define MPD_PLAYLIST_VECTOR_HXX

#include "db/PlaylistInfo.hxx"

#include <string_view>
#include <vector>

class PlaylistVector : protected std::vector<PlaylistInfo> {
protected:
	/**
	 * Caller must lock the #db_mutex.
	 */
	[[gnu::pure]]
	iterator find(std::string_view name) noexcept;

public:
	using std::vector<PlaylistInfo>::empty;
	using std::vector<PlaylistInfo>::begin;
	using std::vector<PlaylistInfo>::end;
	using std::vector<PlaylistInfo>::push_back;
	using std::vector<PlaylistInfo>::erase;

	/**
	 * Caller must lock the #db_mutex.
	 *
	 * @return true if the vector or one of its items was modified
	 */
	bool UpdateOrInsert(PlaylistInfo &&pi) noexcept;

	/**
	 * Caller must lock the #db_mutex.
	 */
	bool erase(std::string_view name) noexcept;

	[[nodiscard]]
	bool exists(std::string_view name) const noexcept;
};

#endif /* SONGVEC_H */
