// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * CompositeStorage is the virtual mount tree behind "mount", "unmount" and
 * "listmounts" (src/command/StorageCommands.cxx) and behind every path the
 * update service opens (src/db/update/Service.cxx).  All of its methods are
 * tree logic plus one delegation to the storage found on the path, so the
 * storages are fakes here: they record what the composite asked them for,
 * which is what these cases actually assert.
 *
 * The two cases at the end cover the plugin registry a mounted URI is
 * resolved through, which needs no configuration either.
 */

#include "storage/CompositeStorage.hxx"
#include "storage/FileInfo.hxx"
#include "storage/MemoryDirectoryReader.hxx"
#include "storage/Registry.hxx"
#include "storage/StorageInterface.hxx"
#include "storage/StoragePlugin.hxx"
#include "fs/AllocatedPath.hxx"
#include "input/InputStream.hxx"
#include "thread/Mutex.hxx"

#include <doctest/doctest.h>

#include <memory>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

/** One listed directory entry: a name and the type its storage reports. */
struct ListedEntry {
	const char *name;
	StorageFileInfo::Type type;
};

/**
 * Builds the entry list of a #MemoryStorageDirectoryReader.  The default
 * #StorageFileInfo leaves every member uninitialised
 * (src/storage/FileInfo.hxx:37), so each entry gets its type explicitly.
 */
MemoryStorageDirectoryReader::List
MakeEntries(std::span<const ListedEntry> wanted)
{
	MemoryStorageDirectoryReader::List entries;

	/* a forward_list is only prepended to, hence the backwards walk */
	for (const auto &entry : wanted | std::views::reverse) {
		entries.emplace_front(entry.name);
		entries.front().info = StorageFileInfo{entry.type};
	}

	return entries;
}

[[gnu::pure]]
const char *
TypeName(StorageFileInfo::Type type) noexcept
{
	switch (type) {
	case StorageFileInfo::Type::OTHER:
		return "other";
	case StorageFileInfo::Type::REGULAR:
		return "regular";
	case StorageFileInfo::Type::DIRECTORY:
		return "directory";
	}

	return "invalid";
}

/**
 * Reads a whole directory into "name=type" strings, so that a failing
 * comparison prints both sides readably.
 */
std::vector<std::string>
ReadAll(StorageDirectoryReader &reader)
{
	std::vector<std::string> result;

	while (const char *name = reader.Read())
		result.push_back(std::string{name} + "="
				 + TypeName(reader.GetInfo(true).type));

	return result;
}

/**
 * A #Storage which does nothing but report what it was asked for.  Every
 * method of #CompositeStorage either answers from the tree itself or hands
 * the remainder of the URI to one of these, so the recorded calls say which.
 */
class FakeStorage final : public Storage {
	std::string absolute;

	/**
	 * #MapToRelativeUTF8() returns a view into this buffer, like a real
	 * storage returns a view into its own path.
	 */
	mutable std::string relative;

public:
	/** what MapFS() answers, empty meaning "no local files here" */
	std::string root_path;

	/** what OpenDirectory() lists */
	std::vector<ListedEntry> listing;

	/* the two ways a storage fails on a request */
	bool fail_getinfo = false;
	bool fail_directory = false;

	mutable unsigned getinfo_calls = 0;
	mutable unsigned directory_calls = 0;
	mutable unsigned open_file_calls = 0;
	mutable std::string last_getinfo;
	mutable std::string last_directory;
	mutable std::string last_open_file;
	mutable bool last_follow = false;

	StorageFileInfo info{StorageFileInfo::Type::REGULAR};

	explicit FakeStorage(std::string absolute_input)
		:absolute(std::move(absolute_input)) {}

	/* virtual methods from class Storage */

	StorageFileInfo
	GetInfo(std::string_view uri, bool follow) override {
		++getinfo_calls;
		last_getinfo = uri;
		last_follow = follow;

		if (fail_getinfo)
			throw std::runtime_error{"fake storage refuses"};

		return info;
	}

	std::unique_ptr<StorageDirectoryReader>
	OpenDirectory(std::string_view uri) override {
		++directory_calls;
		last_directory = uri;

		if (fail_directory)
			throw std::runtime_error{"fake storage cannot list"};

		return std::make_unique<MemoryStorageDirectoryReader>(
			MakeEntries(listing));
	}

	std::string
	MapUTF8(std::string_view uri) const noexcept override {
		if (uri.empty())
			return absolute;

		return absolute + "/" + std::string{uri};
	}

	AllocatedPath
	MapFS(std::string_view uri) const noexcept override {
		if (root_path.empty())
			return nullptr;

		std::string path = uri.empty()
			? root_path
			: root_path + "/" + std::string{uri};

		return AllocatedPath::FromUTF8(std::move(path));
	}

	std::string_view
	MapToRelativeUTF8(std::string_view uri) const noexcept override {
		/* the composite passes the full URI down, and recognising
		   one's own root is the storage's job (this is what
		   LocalStorage does with its path) */
		if (uri.size() <= absolute.size()
		    || uri[absolute.size()] != '/'
		    || uri.substr(0, absolute.size()) != absolute)
			return {};

		relative = std::string{uri.substr(absolute.size() + 1)};
		return relative;
	}

	InputStreamPtr
	OpenFile(std::string_view uri, Mutex &) override {
		++open_file_calls;
		last_open_file = uri;

		/* the composite only forwards, and a real InputStream would
		   need an event loop to exist at all */
		return nullptr;
	}
};

std::vector<std::pair<std::string, std::string>>
CollectMounts(CompositeStorage &composite)
{
	std::vector<std::pair<std::string, std::string>> result;

	composite.VisitMounts(
		[&result](const char *mount_uri, const Storage &storage) {
			result.emplace_back(mount_uri, storage.MapUTF8(""));
		});

	return result;
}

} // namespace

TEST_CASE("[storage] an empty composite resolves nothing")
{
	CompositeStorage composite;
	Mutex mutex;

	CHECK_FALSE(composite.IsMountPoint(""));
	CHECK(composite.GetMount("") == nullptr);
	CHECK(composite.GetMount("a") == nullptr);
	CHECK_FALSE(composite.IsMounted("/music"));

	CHECK(composite.MapUTF8("a/b.mp3").empty());
	CHECK(composite.MapFS("a/b.mp3").IsNull());
	CHECK(composite.MapToRelativeUTF8("a/b.mp3").empty());
	CHECK(composite.OpenFile("a/b.mp3", mutex) == nullptr);

	CHECK_FALSE(composite.Unmount(""));
	CHECK_FALSE(composite.Unmount("a"));

	unsigned visits = 0;
	composite.VisitMounts(
		[&visits](const char *, const Storage &) { ++visits; });
	CHECK(visits == 0);

	/* two different generic messages, one per operation */
	CHECK_THROWS_WITH_AS(composite.GetInfo("a/b.mp3", true),
			     "No such file or directory", std::runtime_error);
	CHECK_THROWS_WITH_AS(composite.OpenDirectory("a"),
			     "No such directory", std::runtime_error);
}

TEST_CASE("[storage] the deepest mount on the path answers for its own part")
{
	CompositeStorage composite;

	auto root_storage = std::make_unique<FakeStorage>("/music");
	root_storage->root_path = "/mnt/music";
	auto *root = root_storage.get();
	composite.Mount("", std::move(root_storage));

	auto outer = std::make_unique<FakeStorage>("smb://server/a");
	auto *outer_storage = outer.get();
	composite.Mount("a", std::move(outer));

	/* the class accepts a nested mount point even though "mount" does
	   not (src/command/StorageCommands.cxx:159) */
	auto inner = std::make_unique<FakeStorage>("smb://server/b");
	inner->root_path = "/mnt/b";
	auto *inner_storage = inner.get();
	composite.Mount("a/b", std::move(inner));

	CHECK(composite.GetMount("") == root);
	CHECK(composite.GetMount("a") == outer_storage);
	CHECK(composite.GetMount("a/b") == inner_storage);
	/* a mount point is a mount point: with a remainder left over this is
	   a path inside it, not a mount point (CompositeStorage.cxx:186) */
	CHECK(composite.GetMount("a/b/c") == nullptr);

	CHECK(composite.MapUTF8("") == "/music");
	CHECK(composite.MapUTF8("z") == "/music/z");
	CHECK(composite.MapUTF8("a/z") == "smb://server/a/z");
	CHECK(composite.MapUTF8("a/b/c/d.mp3") == "smb://server/b/c/d.mp3");

	/* the storage gets the remainder only, and the follow flag as given */
	CHECK(composite.GetInfo("a/b/c", false).IsRegular());
	CHECK(inner_storage->last_getinfo == "c");
	CHECK_FALSE(inner_storage->last_follow);
	CHECK(inner_storage->getinfo_calls == 1);
	CHECK(root->getinfo_calls == 0);
	CHECK(outer_storage->getinfo_calls == 0);

	CHECK(composite.GetInfo("z", true).IsRegular());
	CHECK(root->last_getinfo == "z");
	CHECK(root->last_follow);

	/* MapFS() follows the same rule, and a storage which has no local
	   path says so rather than being skipped */
	CHECK(composite.MapFS("a/b/c") == AllocatedPath::FromUTF8("/mnt/b/c"));
	CHECK(composite.MapFS("z") == AllocatedPath::FromUTF8("/mnt/music/z"));
	CHECK(composite.MapFS("a/z").IsNull());
	/* the mapping is purely lexical: nothing here has to exist, which is
	   why callers which care check the result themselves */
	CHECK(composite.MapFS("nope") == AllocatedPath::FromUTF8("/mnt/music/nope"));
}

TEST_CASE("[storage] an empty segment is a segment of its own")
{
	CompositeStorage composite;

	auto outer = std::make_unique<FakeStorage>("smb://server/a");
	auto *outer_storage = outer.get();
	composite.Mount("a", std::move(outer));

	/* Directory::Find()/Make() skip empty segments
	   (CompositeStorage.cxx:87,106) while FindStorage() does not
	   (ibid.:220), so the empty one stays in the remainder handed down */
	CHECK(composite.MapUTF8("a/") == "smb://server/a");
	CHECK(composite.MapUTF8("a//b") == "smb://server/a//b");

	CHECK(composite.GetInfo("a//b", true).IsRegular());
	CHECK(outer_storage->last_getinfo == "/b");
}

TEST_CASE("[storage] unmounting prunes the directory which held the mount")
{
	CompositeStorage composite;

	composite.Mount("a/b/c", std::make_unique<FakeStorage>("/mnt/c"));

	CHECK(composite.IsMountPoint("a/b/c"));
	/* the parents exist only because something is mounted below them,
	   so the composite answers for them itself */
	CHECK(composite.GetInfo("a", false).IsDirectory());
	CHECK(composite.GetInfo("a/b", true).IsDirectory());
	/* the mount point itself belongs to its storage, not to the tree */
	CHECK(composite.GetInfo("a/b/c", false).IsRegular());

	CHECK(composite.Unmount("a/b/c"));
	CHECK_FALSE(composite.IsMountPoint("a/b/c"));
	/* the empty parents went with it: nothing is a directory any more */
	CHECK_THROWS_WITH_AS(composite.GetInfo("a", false),
			     "No such file or directory", std::runtime_error);
	CHECK_FALSE(composite.Unmount("a/b/c"));
}

TEST_CASE("[storage] a sibling or a storage keeps the parent directory")
{
	CompositeStorage composite;

	composite.Mount("a/b", std::make_unique<FakeStorage>("/mnt/b"));
	composite.Mount("a/c", std::make_unique<FakeStorage>("/mnt/c"));

	CHECK(composite.Unmount("a/b"));
	/* "a" still holds a mount, so it is still a virtual directory */
	CHECK(composite.IsMountPoint("a/c"));
	CHECK(composite.GetInfo("a", false).IsDirectory());
	CHECK_FALSE(composite.Unmount("a/b"));

	CHECK(composite.Unmount("a/c"));
	CHECK_THROWS_WITH_AS(composite.GetInfo("a", false),
			     "No such file or directory", std::runtime_error);

	/* a directory with a storage of its own is never empty */
	auto outer = std::make_unique<FakeStorage>("/mnt/a");
	auto *outer_storage = outer.get();
	composite.Mount("a", std::move(outer));
	composite.Mount("a/b", std::make_unique<FakeStorage>("/mnt/b"));
	CHECK(composite.Unmount("a/b"));
	CHECK(composite.IsMountPoint("a"));
	CHECK(composite.GetInfo("a", false).IsRegular());
	CHECK(outer_storage->last_getinfo.empty());
}

TEST_CASE("[storage] unmount refuses what was never a mount point")
{
	CompositeStorage composite;

	composite.Mount("a/b/c", std::make_unique<FakeStorage>("/mnt/c"));

	/* an intermediate virtual directory is not a mount point */
	CHECK_FALSE(composite.Unmount("a/b"));
	CHECK_FALSE(composite.Unmount("nope"));
	CHECK_FALSE(composite.Unmount("a/b/c/d"));
	/* there is no storage at the root here */
	CHECK_FALSE(composite.Unmount(""));

	/* none of that damaged the tree */
	CHECK(composite.IsMountPoint("a/b/c"));

	auto root_storage = std::make_unique<FakeStorage>("/music");
	composite.Mount("", std::move(root_storage));
	CHECK(composite.Unmount(""));
	CHECK_FALSE(composite.IsMountPoint(""));
	CHECK(composite.IsMountPoint("a/b/c"));
}

TEST_CASE("[storage] listmounts walks the tree in lexicographic order")
{
	CompositeStorage composite;

	composite.Mount("", std::make_unique<FakeStorage>("/music"));
	composite.Mount("b", std::make_unique<FakeStorage>("smb://server/b"));
	composite.Mount("a/x", std::make_unique<FakeStorage>("/mnt/x"));
	composite.Mount("a/y", std::make_unique<FakeStorage>("/mnt/y"));

	/* the order is std::map's, and a directory without a storage is
	   skipped while its children still get their full mount point */
	CHECK(CollectMounts(composite) ==
	      std::vector<std::pair<std::string, std::string>>{
		      {"", "/music"},
		      {"a/x", "/mnt/x"},
		      {"a/y", "/mnt/y"},
		      {"b", "smb://server/b"},
	      });
}

TEST_CASE("[storage] IsMounted recognises a storage by its mapped root")
{
	CompositeStorage composite;

	composite.Mount("a", std::make_unique<FakeStorage>("/mnt/a"));

	CHECK(composite.IsMounted("/mnt/a"));
	CHECK_FALSE(composite.IsMounted("/mnt/b"));
	/* compared for equality, not as a prefix (CompositeStorage.hxx:157) */
	CHECK_FALSE(composite.IsMounted("/mnt/a/deeper"));
	CHECK_FALSE(composite.IsMounted("mnt/a"));

	/* what "mount" refuses with "This storage is already mounted"
	   (src/command/StorageCommands.cxx:175) */
	composite.Mount("b", std::make_unique<FakeStorage>("/mnt/a"));
	CHECK(composite.IsMounted("/mnt/a"));
	CHECK(CollectMounts(composite) ==
	      std::vector<std::pair<std::string, std::string>>{
		      {"a", "/mnt/a"},
		      {"b", "/mnt/a"},
	      });
}

TEST_CASE("[storage] a virtual directory shadows the storage's error")
{
	CompositeStorage composite;

	auto root_storage = std::make_unique<FakeStorage>("/music");
	root_storage->fail_getinfo = true;
	auto *root = root_storage.get();
	composite.Mount("", std::move(root_storage));
	composite.Mount("v/x", std::make_unique<FakeStorage>("/mnt/x"));

	/* the storage was asked and refused, but the mount below "v" makes
	   it a directory after all (CompositeStorage.cxx:243,248) */
	CHECK(composite.GetInfo("v", false).IsDirectory());
	CHECK(root->getinfo_calls == 1);
	CHECK(root->last_getinfo == "v");

	/* with no virtual directory to fall back on, the original exception
	   is rethrown rather than replaced (ibid.:253) */
	CHECK_THROWS_WITH_AS(composite.GetInfo("gone", false),
			     "fake storage refuses", std::runtime_error);
}

TEST_CASE("[storage] MapToRelativeUTF8 answers from the root, then rebuilds")
{
	CompositeStorage composite;

	/* a root storage which recognises the mount point below it as well */
	composite.Mount("", std::make_unique<FakeStorage>("x"));
	composite.Mount("y", std::make_unique<FakeStorage>("x/y"));

	/* the root storage is asked first and its answer is returned
	   untouched (CompositeStorage.cxx:314-318) */
	CHECK(composite.MapToRelativeUTF8("x/y/z") == "y/z");
	CHECK(composite.MapToRelativeUTF8("x/z") == "z");

	CompositeStorage nested;
	nested.Mount("", std::make_unique<FakeStorage>("/music"));
	nested.Mount("a/b", std::make_unique<FakeStorage>("a/b"));

	/* the mount names are put back in front on the way up, which is the
	   identity here because the storage's root is its mount point */
	CHECK(nested.MapToRelativeUTF8("a/b/x.mp3") == "a/b/x.mp3");
	/* the root of a storage is not inside it */
	CHECK(nested.MapToRelativeUTF8("a/b").empty());
	CHECK(nested.MapToRelativeUTF8("a/bc/x.mp3").empty());
	CHECK(nested.MapToRelativeUTF8("z").empty());

	/* one buffer per composite (the mutable member at
	   CompositeStorage.hxx:69), so only the last answer is valid and
	   each call has to be read before the next one */
	CHECK(nested.MapToRelativeUTF8("a/b/one.mp3") == "a/b/one.mp3");
	CHECK(nested.MapToRelativeUTF8("a/b/two.mp3") == "a/b/two.mp3");
}

TEST_CASE("[storage] OpenFile hands the remainder to the mounted storage")
{
	CompositeStorage composite;
	Mutex mutex;

	auto outer = std::make_unique<FakeStorage>("smb://server/a");
	auto *outer_storage = outer.get();
	composite.Mount("a", std::move(outer));

	CHECK(composite.OpenFile("a/x.mp3", mutex) == nullptr);
	CHECK(outer_storage->open_file_calls == 1);
	CHECK(outer_storage->last_open_file == "x.mp3");

	/* outside every mount nobody is asked at all */
	CHECK(composite.OpenFile("z", mutex) == nullptr);
	CHECK(outer_storage->open_file_calls == 1);
	CHECK(outer_storage->last_open_file == "x.mp3");
}

TEST_CASE("[storage] OpenDirectory mixes the mount names into the listing")
{
	CompositeStorage composite;

	auto root_storage = std::make_unique<FakeStorage>("/music");
	root_storage->listing = {
		{"z.mp3", StorageFileInfo::Type::REGULAR},
		{"shared", StorageFileInfo::Type::DIRECTORY},
	};
	auto *root = root_storage.get();
	composite.Mount("", std::move(root_storage));
	composite.Mount("fresh", std::make_unique<FakeStorage>("/mnt/fresh"));
	/* mounting over a name the directory really has must not list it
	   twice (CompositeStorage.cxx:48) */
	composite.Mount("shared", std::make_unique<FakeStorage>("/mnt/shared"));

	auto reader = composite.OpenDirectory("");
	CHECK(root->directory_calls == 1);
	CHECK(root->last_directory.empty());

	/* the storage's entries come first in its own order, then the
	   virtual names in theirs */
	CHECK(ReadAll(*reader) ==
	      std::vector<std::string>{"z.mp3=regular", "shared=directory",
				       "fresh=directory"});
}

TEST_CASE("[storage] a storage which cannot list still shows the mounts")
{
	CompositeStorage composite;

	auto root_storage = std::make_unique<FakeStorage>("/music");
	root_storage->fail_directory = true;
	auto *root = root_storage.get();
	composite.Mount("", std::move(root_storage));
	composite.Mount("fresh", std::make_unique<FakeStorage>("/mnt/fresh"));

	/* the error is swallowed (CompositeStorage.cxx:276-278) and the
	   virtual entries stand alone */
	auto reader = composite.OpenDirectory("");
	CHECK(root->directory_calls == 1);
	CHECK(ReadAll(*reader) == std::vector<std::string>{"fresh=directory"});
}

TEST_CASE("[storage] a plain listing ends after its last entry")
{
	const std::vector<ListedEntry> wanted{
		{"a.mp3", StorageFileInfo::Type::REGULAR},
		{"b", StorageFileInfo::Type::DIRECTORY},
		{"c.ogg", StorageFileInfo::Type::OTHER},
	};

	MemoryStorageDirectoryReader reader{MakeEntries(wanted)};

	/* the first Read() must not consume the entry it returns
	   (MemoryDirectoryReader.cxx:11-14), or the listing loses one name */
	auto names = ReadAll(reader);
	CHECK(names == std::vector<std::string>{"a.mp3=regular",
						"b=directory",
						"c.ogg=other"});

	MemoryStorageDirectoryReader empty{MakeEntries({})};
	CHECK(empty.Read() == nullptr);
}

TEST_CASE("[storage] a plugin recognises its URI prefixes")
{
	static constexpr const char *const prefixes[] = {
		"smb://", "cifs://", nullptr,
	};
	static constexpr StoragePlugin plugin{"fake", prefixes, nullptr};
	static constexpr StoragePlugin no_prefixes{"fake", nullptr, nullptr};

	CHECK(plugin.SupportsUri("smb://server/share"));
	/* the scheme is compared without case (StoragePlugin.cxx:14) */
	CHECK(plugin.SupportsUri("SMB://server/share"));
	CHECK(plugin.SupportsUri("cifs://server/share"));

	CHECK_FALSE(plugin.SupportsUri(""));
	/* the prefix has to start at the very first character, and a URI
	   shorter than it is not a match either (ibid.:13-17) */
	CHECK_FALSE(plugin.SupportsUri("xsmb://server/share"));
	CHECK_FALSE(plugin.SupportsUri("smb:/server/share"));
	CHECK_FALSE(plugin.SupportsUri("smb:/"));

	/* without a prefix list the plugin claims nothing at all, which is how
	   the "local" plugin keeps out of URI resolution
	   (src/storage/plugins/LocalStorage.cxx:171-175) */
	CHECK_FALSE(no_prefixes.SupportsUri("fake://x"));
	CHECK_FALSE(no_prefixes.SupportsUri(""));
}

TEST_CASE("[storage] the registry resolves the name and the URI")
{
	/* the table grows with the optional plugins (Registry.cxx:16-31), so
	   this asserts only what holds in every configuration: "local" is in
	   all of them (src/storage/plugins/CMakeLists.txt:2-4) */
	const StoragePlugin *local = GetStoragePluginByName("local");
	REQUIRE(local != nullptr);
	CHECK(local->prefixes == nullptr);

	/* the name is compared with strcmp, so neither a prefix of it nor a
	   different spelling finds anything (Registry.cxx:38) */
	CHECK(GetStoragePluginByName("loc") == nullptr);
	CHECK(GetStoragePluginByName("Local") == nullptr);
	CHECK(GetStoragePluginByName("") == nullptr);

	/* a plain path names no plugin: "mount" answers "Unrecognized storage
	   URI" for it (src/command/StorageCommands.cxx:180-183) while
	   "music_directory" takes the local storage without going through the
	   registry at all (src/storage/Configured.cxx:48-54) */
	CHECK(GetStoragePluginByUri("/music") == nullptr);
	CHECK(GetStoragePluginByUri("music/a.mp3") == nullptr);
	/* and so does a scheme no built plugin claims */
	CHECK(GetStoragePluginByUri("testq://server/share") == nullptr);
}
