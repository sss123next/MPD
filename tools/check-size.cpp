// Quick check of key struct sizes
#include <cstdio>
#include <cstdint>
#include <chrono>
#include <string>

// ---- Minimal forward declarations to measure sizes ----
enum TagType : uint8_t;
struct TagItem { TagType type; char value[1]; };
struct IntrusiveListHook { void *prev, *next; };

struct SongMin {
    IntrusiveListHook hook;
    void *parent;
    std::string filename;
    std::string target;
    // Tag isn't fully defined here but we can estimate
    // We'll rely on the compiler output
};

struct DetachedSongMin {
    std::string uri;
    std::string real_uri;
    // Tag is similar
};

int main() {
    printf("=== Key struct sizes (estimated from compiler) ===\n");
    printf("sizeof(IntrusiveListHook) = %zu\n", sizeof(IntrusiveListHook));
    printf("sizeof(std::string)      = %zu\n", sizeof(std::string));
    printf("sizeof(TagItem)          = %zu\n", sizeof(TagItem));
    printf("sizeof(void*)            = %zu\n", sizeof(void*));
    printf("sizeof(int)              = %zu\n", sizeof(int));
    printf("sizeof(unsigned)         = %zu\n", sizeof(unsigned));
    printf("sizeof(uint8_t)          = %zu\n", sizeof(uint8_t));
    printf("sizeof(uint32_t)         = %zu\n", sizeof(uint32_t));
    printf("sizeof(uint64_t)         = %zu\n", sizeof(uint64_t));
    printf("sizeof(std::chrono::system_clock::time_point) = %zu\n",
           sizeof(std::chrono::system_clock::time_point));
    printf("\n");

    // Estimate Song size
    printf("=== Estimated sizes ===\n");
    size_t songSize = sizeof(IntrusiveListHook) + sizeof(void*) // parent ref
        + sizeof(std::string) * 2  // filename + target
        + 32  // Tag: SignedSongTime(8) + bool(1) + short(2) + padding + unique_ptr(8) ≈ 24
              // actually more like 32
        + sizeof(std::chrono::system_clock::time_point) * 2  // mtime, added
        + 8 + 8  // start_time, end_time (SignedSongTime = 8 each)
        + 4      // AudioFormat
        + 2      // bools
        + 6;     // padding
    printf("Estimated sizeof(Song) ≈ %zu bytes\n", songSize);

    size_t dsSize = sizeof(std::string) * 2  // uri, real_uri
        + 32  // Tag
        + sizeof(std::chrono::system_clock::time_point) * 2  // mtime, added
        + 8 + 8  // start_time, end_time
        + 4;     // AudioFormat
    printf("Estimated sizeof(DetachedSong) ≈ %zu bytes\n", dsSize);

    printf("\n=== Memory estimate for 65000 songs ===\n");
    const unsigned n = 65000;

    // Per-song tag items: avg 10 items × 8 bytes pointer = 80 bytes heap
    size_t songTotal = n * songSize;  // Song structs
    size_t tagArrays = n * 10 * sizeof(void*);  // Tag::items arrays
    size_t filenameHeap = n * 55;  // avg filename 45 chars + malloc overhead ~10
    size_t tagPoolUnique = 100000 * (24 + 20);  // 100k unique tag strings × 44 bytes
    size_t totalDb = songTotal + tagArrays + filenameHeap + tagPoolUnique;

    printf("Song structs:            %zu MB\n", songTotal / 1024 / 1024);
    printf("Tag items arrays:        %zu MB\n", tagArrays / 1024 / 1024);
    printf("Filename heap:           %zu MB\n", filenameHeap / 1024 / 1024);
    printf("Tag pool (unique vals):  %zu MB\n", tagPoolUnique / 1024 / 1024);
    printf("Total DB estimate:       %zu MB\n", totalDb / 1024 / 1024);

    // Queue with same 65k songs
    size_t queueItems = n * 24;  // Queue::Item per song
    size_t queueOrder = n * 4;
    size_t queueIdTable = n * 4 * 4;  // HASH_MULT = 4
    size_t detachedSongs = n * dsSize;
    size_t detachedTagArrs = n * 10 * sizeof(void*);
    size_t totalQueue = queueItems + queueOrder + queueIdTable + detachedSongs + detachedTagArrs;

    printf("\nQueue items array:       %zu MB\n", queueItems / 1024 / 1024);
    printf("Queue order array:       %zu MB\n", queueOrder / 1024 / 1024);
    printf("Queue IdTable:           %zu MB\n", queueIdTable / 1024 / 1024);
    printf("DetachedSong objects:    %zu MB\n", detachedSongs / 1024 / 1024);
    printf("DetachedSong tag arrays: %zu MB\n", detachedTagArrs / 1024 / 1024);
    printf("Total queue estimate:    %zu MB\n", totalQueue / 1024 / 1024);

    printf("\nGrand total estimate:    %zu MB\n", (totalDb + totalQueue) / 1024 / 1024);
    printf("User reports:            200-300 MB\n");
    printf("Discrepancy:             %zu-%zu MB unaccounted\n",
           (200*1024*1024 - (totalDb + totalQueue)) / 1024 / 1024,
           (300*1024*1024 - (totalDb + totalQueue)) / 1024 / 1024);

    return 0;
}
