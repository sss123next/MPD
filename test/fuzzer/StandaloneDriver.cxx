// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
  Standalone entry point for the fuzz targets, used when libFuzzer is not
  available.

  libFuzzer is a clang runtime library, so a target written for it has no
  main() at all and the gcc of this tree cannot link one either.  This file
  provides the missing main(), which turns a fuzz target into a replay
  harness: every named file is read and handed to LLVMFuzzerTestOneInput() as
  one input, and standard input is used when no file is named.

  It is a replay harness, not a fuzzer - it neither generates nor mutates
  inputs.  The sanitizers which the build still enables are the whole point:
  an input which makes the target fault aborts the process with a non-zero
  exit status, so a corpus stays useful in a configuration which has no
  fuzzer engine.
*/

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

extern "C" int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static std::vector<uint8_t>
ReadStream(std::istream &stream)
{
	const std::vector<char> raw{std::istreambuf_iterator<char>(stream),
				    std::istreambuf_iterator<char>()};

	return {reinterpret_cast<const uint8_t *>(raw.data()),
		reinterpret_cast<const uint8_t *>(raw.data()) + raw.size()};
}

static void
Run(const std::vector<uint8_t> &data)
{
	if (data.empty())
		/* data() of an empty vector does not point at an array of
		   one element, and the target may read it */
		return;

	LLVMFuzzerTestOneInput(data.data(), data.size());
}

int
main(int argc, char **argv)
{
	if (argc < 2) {
		Run(ReadStream(std::cin));
		return 0;
	}

	int failures = 0;

	for (int i = 1; i < argc; ++i) {
		/* The name is printed before the input is parsed, and
		   flushed: a sanitizer report aborts the process without
		   giving buffered stdout a chance to arrive, and the name of
		   the guilty file is precisely the line such a report is
		   missing. */
		std::printf("%s\n", argv[i]);
		std::fflush(stdout);

		std::ifstream in(argv[i], std::ios::binary);
		if (!in.is_open()) {
			std::fprintf(stderr, "%s: cannot open\n", argv[i]);
			++failures;
			continue;
		}

		Run(ReadStream(in));

		if (in.bad()) {
			std::fprintf(stderr, "%s: read error\n", argv[i]);
			++failures;
		}
	}

	return failures != 0 ? 1 : 0;
}
