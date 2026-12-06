// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "UriPool.hxx"

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/mman.h>

#ifdef MAP_NORESERVE
static constexpr int MAP_NORESERVE_FLAG = MAP_NORESERVE;
#else
static constexpr int MAP_NORESERVE_FLAG = 0;
#endif
#endif

#include <algorithm>
#include <cstring>
#include <utility>

/* The arena is one virtual range of address space which is committed
   lazily: on POSIX an untouched PROT_NONE mapping extended with
   MAP_FIXED, on Windows a MEM_RESERVE range committed piece by piece.
   #ReleaseArena() drops the whole range at once on both, which is what
   the two callers below want. */
#ifdef _WIN32
static char *
ReserveArena(size_t size) noexcept {
	return (char *)::VirtualAlloc(nullptr, size, MEM_RESERVE,
				      PAGE_NOACCESS);
}

static bool
CommitArena(char *address, size_t size) noexcept {
	/* The address is a multiple of #CHUNK past a reservation which is
	   aligned to the allocation granularity, so neither the page nor
	   the granularity rounding can push it outside the range. */
	return ::VirtualAlloc(address, size, MEM_COMMIT,
			      PAGE_READWRITE) != nullptr;
}

static void
ReleaseArena(char *base, size_t size) noexcept {
	(void)size;
	::VirtualFree(base, 0, MEM_RELEASE);
}
#else
static char *
ReserveArena(size_t size) noexcept {
	void *p = ::mmap(nullptr, size, PROT_NONE,
			 MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE_FLAG, -1, 0);
	return p == MAP_FAILED ? nullptr : (char *)p;
}

static bool
CommitArena(char *address, size_t size) noexcept {
	return ::mmap(address, size, PROT_READ|PROT_WRITE,
		      MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED, -1, 0) != MAP_FAILED;
}

static void
ReleaseArena(char *base, size_t size) noexcept {
	::munmap(base, size);
}
#endif

[[gnu::pure]]
static uint32_t
HashUri(std::string_view uri) noexcept
{
	/* FNV-1a */
	uint64_t h = 14695981039346656037ull;
	for (char c : uri) {
		h ^= (unsigned char)c;
		h *= 1099511628211ull;
	}

	/* the table index uses the low bits, so fold the high ones in */
	return (uint32_t)(h ^ (h >> 32));
}

void
UriPool::Reserve() noexcept
{
	if (base != nullptr)
		return;

	base = ReserveArena(RESERVE);
}

bool
UriPool::Commit(uint32_t end) noexcept
{
	Reserve();
	if (base == nullptr || end > RESERVE)
		return false;

	while (committed < end) {
		const size_t size = std::min(CHUNK, RESERVE - committed);
		if (!CommitArena(base + committed, size))
			return false;

		committed += size;
	}

	return true;
}

void
UriPool::Grow()
{
	const size_t new_size = table.empty() ? 1024u : table.size() * 2;
	std::vector<uint32_t> new_table(new_size, EMPTY);
	const size_t mask = new_size - 1;

	for (const uint32_t slot_value : table) {
		if (slot_value == EMPTY)
			continue;

		size_t i = HashUri(At(slot_value)) & mask;
		while (new_table[i] != EMPTY)
			i = (i + 1) & mask;

		new_table[i] = slot_value;
	}

	table = std::move(new_table);
}

std::string_view
UriPool::Intern(std::string_view uri) noexcept
{
	if (uri.empty())
		return {};

	if (table.empty())
		Grow();

	const size_t mask = table.size() - 1;
	size_t i = HashUri(uri) & mask;
	while (table[i] != EMPTY) {
		const char *existing = At(table[i]);
		if (std::memcmp(existing, uri.data(), uri.size()) == 0 &&
		    existing[uri.size()] == '\0')
			/* already pooled */
			return std::string_view(existing, uri.size());

		i = (i + 1) & mask;
	}

	const uint32_t here = offset;
	if (!Commit(here + (uint32_t)uri.size() + 1))
		return {};

	char *dest = base + here;
	std::memcpy(dest, uri.data(), uri.size());
	dest[uri.size()] = '\0';
	offset += (uint32_t)uri.size() + 1;

	table[i] = here + 1;
	++count;
	bytes += uri.size();

	/* keep the load factor below 0.7 */
	if ((count + 1) * 10 >= table.size() * 7)
		Grow();

	return std::string_view(dest, uri.size());
}

void
UriPool::Clear() noexcept
{
	if (base != nullptr) {
		/* drop the reservation with its committed pages; the
		   next Intern() maps a fresh one */
		ReleaseArena(base, RESERVE);
		base = nullptr;
	}

	committed = 0;
	offset = 0;
	count = 0;
	bytes = 0;

	std::vector<uint32_t> new_table;
	table.swap(new_table);
}

UriPool::~UriPool() noexcept
{
	if (base != nullptr)
		ReleaseArena(base, RESERVE);
}
