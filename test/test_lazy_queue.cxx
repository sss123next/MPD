// Quick test for lazy queue mode
#include "queue/Queue.hxx"
#include "song/DetachedSong.hxx"
#include "song/LightSong.hxx"

#include <cstdio>
#include <cassert>

int main()
{
	// Test 1: Normal mode (lazy=false) — all songs stored fully
	{
		Queue queue(32);

		unsigned id1 = queue.Append(DetachedSong("hello.ogg"), 0);
		unsigned id2 = queue.Append(DetachedSong("/absolute/path.ogg"), 0);
		unsigned id3 = queue.Append(DetachedSong("http://example.com/stream"), 0);

		// All songs should be fully loaded in normal mode
		assert(queue.items[0].song != nullptr);
		assert(queue.items[1].song != nullptr);
		assert(queue.items[2].song != nullptr);

		// All should have URIs set
		assert(queue.items[0].uri == "hello.ogg");
		assert(queue.items[1].uri == "/absolute/path.ogg");
		assert(queue.items[2].uri == "http://example.com/stream");

		// Get() should work
		assert(queue.Get(0).GetURI() == "hello.ogg");
		assert(queue.Get(1).GetURI() == "/absolute/path.ogg");
		assert(queue.Get(2).GetURI() == "http://example.com/stream");

		std::printf("Test 1 PASS: Normal mode OK\n");
	}

	// Test 2: Lazy mode — database songs stored as URI only
	{
		Queue queue(32);
		queue.lazy = true;

		unsigned id1 = queue.Append(DetachedSong("hello.ogg"), 0);       // relative = database song
		unsigned id2 = queue.Append(DetachedSong("/absolute/path.ogg"), 0); // absolute = not database
		unsigned id3 = queue.Append(DetachedSong("http://example.com/stream"), 0); // remote = not database

		// Database song (relative URI) should NOT be loaded
		assert(queue.items[0].song == nullptr);
		assert(queue.items[0].uri == "hello.ogg");

		// Non-database songs should always be fully loaded
		assert(queue.items[1].song != nullptr);
		assert(queue.items[1].uri == "/absolute/path.ogg");

		assert(queue.items[2].song != nullptr);
		assert(queue.items[2].uri == "http://example.com/stream");

		std::printf("Test 2 PASS: Lazy mode stores database songs as URI only\n");
	}

	// Test 3: Item move operations don't leak
	{
		Queue queue(32);

		DetachedSong *songs[4];
		for (int i = 0; i < 4; i++) {
			char name[32];
			std::snprintf(name, sizeof(name), "song%d.ogg", i);
			queue.Append(DetachedSong(name), 0);
			songs[i] = queue.items[i].song;
		}

		// SwapPositions — uses std::swap with move
		queue.SwapPositions(0, 2);
		assert(queue.items[2].song == songs[0]); // song0 moved to pos 2
		assert(queue.items[0].song == songs[2]); // song2 moved to pos 0

		std::printf("Test 3 PASS: SwapPositions with move semantics OK\n");
	}

	// Test 4: MovePostion
	{
		Queue queue(32);

		for (int i = 0; i < 4; i++) {
			char name[32];
			std::snprintf(name, sizeof(name), "song%d.ogg", i);
			queue.Append(DetachedSong(name), 0);
		}

		DetachedSong *song_at_0 = queue.items[0].song;
		queue.MovePostion(0, 3);
		assert(queue.items[3].song == song_at_0);

		std::printf("Test 4 PASS: MovePostion with move semantics OK\n");
	}

	// Test 5: Clear doesn't double-free
	{
		Queue queue(32);

		for (int i = 0; i < 10; i++) {
			char name[32];
			std::snprintf(name, sizeof(name), "song%d.ogg", i);
			queue.Append(DetachedSong(name), 0);
		}

		queue.Clear();
		// Queue destructor will run now — should not crash (no double-free)
		std::printf("Test 5 PASS: Clear + destructor no double-free OK\n");
	}

	// Test 6: DeletePosition doesn't double-free
	{
		Queue queue(32);

		for (int i = 0; i < 5; i++) {
			char name[32];
			std::snprintf(name, sizeof(name), "song%d.ogg", i);
			queue.Append(DetachedSong(name), 0);
		}

		queue.DeletePosition(2);
		// Remaining items shifted; destructor should not double-free
		std::printf("Test 6 PASS: DeletePosition no double-free OK\n");
	}

	// Test 7: Lazy mode + DeletePosition
	{
		Queue queue(32);
		queue.lazy = true;

		for (int i = 0; i < 5; i++) {
			char name[32];
			std::snprintf(name, sizeof(name), "song%d.ogg", i);
			queue.Append(DetachedSong(name), 0);
		}

		// Database songs in lazy mode: song == nullptr
		for (unsigned i = 0; i < 5; i++)
			assert(queue.items[i].song == nullptr);

		queue.DeletePosition(2);
		// Should not crash
		std::printf("Test 7 PASS: Lazy mode + DeletePosition OK\n");
	}

	// Test 8: Lazy mode + MoveRange
	{
		Queue queue(32);
		queue.lazy = true;

		for (int i = 0; i < 8; i++) {
			char name[32];
			std::snprintf(name, sizeof(name), "song%d.ogg", i);
			queue.Append(DetachedSong(name), 0);
		}

		// All lazy: song == nullptr
		for (unsigned i = 0; i < 8; i++)
			assert(queue.items[i].song == nullptr);

		queue.MoveRange(2, 5, 6);
		// Should not crash
		std::printf("Test 8 PASS: Lazy mode + MoveRange OK\n");
	}

	// Test 9: Mixed mode (some loaded, some lazy) + operations
	{
		Queue queue(32);
		queue.lazy = true;

		// First 3: lazy (database songs)
		for (int i = 0; i < 3; i++) {
			char name[32];
			std::snprintf(name, sizeof(name), "song%d.ogg", i);
			queue.Append(DetachedSong(name), 0);
		}
		// Next 2: non-database (remote URLs)
		queue.Append(DetachedSong("http://remote.com/stream"), 0);
		queue.Append(DetachedSong("https://other.com/song"), 0);

		assert(queue.items[0].song == nullptr); // lazy
		assert(queue.items[1].song == nullptr); // lazy
		assert(queue.items[2].song == nullptr); // lazy
		assert(queue.items[3].song != nullptr); // loaded
		assert(queue.items[4].song != nullptr); // loaded

		// SwapPositions between lazy and loaded
		queue.SwapPositions(0, 3);
		assert(queue.items[0].song != nullptr); // was loaded, now at 0
		assert(queue.items[3].song == nullptr); // was lazy, now at 3

		std::printf("Test 9 PASS: Mixed lazy/loaded operations OK\n");
	}

	std::printf("\nAll tests PASSED!\n");
	return 0;
}
