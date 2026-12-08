Testing
#######

Introduction
************

The test suite uses `doctest <https://github.com/doctest/doctest>`__ for
assertions and trompeloeil for mocks, both taken from the build environment
rather than vendored into the tree.  Like the Meson suite it replaced, there
is one executable per area, and the sources of an area are selected by the
same feature flags which guard the library itself, so an executable never
claims to cover code which this configuration did not build.

A configuration with every optional dependency switched off registers 26
suites: ``test-argparser``, ``test-buffer``, ``test-co``, ``test-config``,
``test-db``, ``test-decoder``, ``test-filter``, ``test-fs``, ``test-icy``,
``test-input``, ``test-io``, ``test-memory``, ``test-net``, ``test-output``,
``test-pcm``, ``test-playlist``, ``test-playlist-plugins``,
``test-protocol``, ``test-queue``, ``test-song``, ``test-sticker``,
``test-storage``, ``test-tag``, ``test-time``, ``test-uri`` and
``test-util``.  Five more are
written in ``test/CMakeLists.txt`` but stay
unregistered until their dependency is built: ``test-icu`` and ``test-sqlite``
need ICU and SQLite, ``test-encoder`` needs Opus, ``test-archive`` needs
libbz2, and ``test-live`` appears only when ``MPD_TEST_MPD`` was already set
when :program:`cmake` ran (see `Live suites`_).

``test/`` is configured only with ``-DBUILD_TESTING=ON``; without that option
the directory is absent from the build system entirely.

Running the suite
*****************

::

   cmake -S . -B build -G Ninja -DBUILD_TESTING=ON
   cmake --build build
   ctest --test-dir build --output-on-failure

:program:`ctest` must not run after a build which failed.  A failed build
leaves the binaries of the previous successful one in place, and
:program:`ctest` has no way to notice they are stale: it reports
``100% tests passed`` while running exactly those.  Gate on the exit code of
the build step itself.

Counting suites
***************

::

   grep -c '^[[:space:]]*add_test(NAME' test/CMakeLists.txt

The anchor is not decoration.  Without it the count includes the comment
lines of that very file which quote the pattern (measured: 33 against 31
calls); anchored to the first column it loses the calls which sit inside
``if()`` blocks (measured: 25 of the same 31).  Counting source files instead
of ``add_test`` calls would be worse still: files which the current
configuration excludes would be counted as covered.

The number of *registered* tests is always lower, because a suite whose
dependency was not configured is not registered at all, and neither is one
whose cases all skip (see `Live suites`_).  What the current configuration
really registers is::

   ctest --test-dir build -N

Measured across the configurations this tree is checked in: 26 with no
optional dependencies, 28 with ``-DENABLE_ICU=ON -DENABLE_SQLITE=ON``, 27
with ``-DENABLE_OPUS=ON`` (the encoder suite, which needs Opus) and 27 with
``-DENABLE_BZIP2=ON`` (the archive suite, which needs libbz2).  A flag need
not add a suite to change what is covered: ``-DENABLE_FFMPEG=ON`` registers
the same 26, because its cases join the sources of the existing
``test-decoder`` rather than forming a suite of their own.

The case count of a *registered* suite moves with the flags too, because the
sources inside a suite are gated the same way.  Measured: ``test-decoder``
reports 2 cases and 16 assertions in a default configuration and 6 cases and
52 assertions with ``-DENABLE_FFMPEG=ON``.  ``test-sticker`` shows the same
from the other side: it is registered in every configuration, but only
``src/sticker/AllowedTags.cxx`` is compiled unconditionally, so it reports 3
cases and 62 assertions with no optional dependencies and 7 cases and 151
assertions once SQLite brings in ``TagSticker.cxx``.  An expectation of the
form "suite X has N cases" is meaningful only together with the configuration
it was measured in.

Running one suite or one case
*****************************

::

   ./build/test/test-config --list-test-cases
   ./build/test/test-config -tc="ConfigBlock: parameter lookup is exact-match and first-wins"

Both mistakes below exit with status 0, so read the summary line of the run
rather than trusting its exit code:

* ``-tc name``, a space where the ``=`` belongs, is not a filter at all,
  and the whole executable runs (measured: 30 cases run where one was
  intended);
* ``-tc=typo`` selects nothing: the report says ``0 passed | 30 skipped`` and
  the exit code stays 0.

Live suites
***********

``test-live`` talks to a running :program:`mpd` over a socket and reads the
environment at run time:

``MPD_TEST_MPD``
   path to a unix socket or ``host:port`` of a server to talk to.  Without
   it every case of the suite skips.

``MPD_TEST_MPD_MUTATE``
   additionally permits cases which change the server state (clearing the
   queue, adding entries, triggering an update).  Set it only against a
   disposable instance.

Note that a value pointing at a *dead* server is a hard failure, not a skip:
if the variable is set, the suite expects to reach a server.

Because the variable is read by CMake at configure time, the suite enters
:program:`ctest` only if it was already set when ``cmake`` ran::

   MPD_TEST_MPD=/nonexistent cmake -S . -B build -G Ninja -DBUILD_TESTING=ON

The registered ``add_test`` is deliberately conditional: a suite which
skipped all of its cases reports ``0 | 0 passed | 0 failed`` and an exit code
of 0, so an unconditional registration would show a run which tested nothing
as a passing test.

The supported way to run it is the one-shot harness, which starts a private
:program:`mpd` in a temporary directory (its own database, a ``null`` output,
unix socket only), exports both variables and kills the server on exit::

   MPD_BIN=build/src/mpd bash test/live/with-mpd.sh -- \
     ctest --test-dir build --output-on-failure

The harness overrides ``MPD_TEST_MPD`` with the socket of the instance it
started, so the value seen by ``cmake`` only has to exist.  Scratch files for
experiments belong under ``build/``, which is ignored by git.

Writing tests
*************

These are the cases where a mistake does not fail the build but silently
produces a wrong verdict:

* ``doctest::doctest`` in nixpkgs is an ``INTERFACE`` target, so each test
  executable compiles ``test/doctest_main.cxx`` itself; a target which
  forgets it links but has no ``main``.
* A dependency belongs to the library which uses the symbol, not to the test
  target.  Static archives are scanned left to right, so a library listed at
  the final ``target_link_libraries`` line of the test can land *before* the
  archive which needs it: ``undefined reference`` in the test, while the
  ``mpd`` executable links fine because it wraps its libraries in
  ``--start-group``.
* A cycle between two of our own archives is declared rather than patched:
  naming the edge in both ``target_link_libraries`` lines (``archive_glue``
  and ``input_glue`` name each other) lets CMake emit the link group itself.
  Hand-writing ``-Wl,--start-group`` into a test target would link too, and
  would be the wrong fix -- it hides the cycle instead of stating it.
* Two ``const char *`` are compared **by address** unless
  ``DOCTEST_CONFIG_TREAT_CHAR_STAR_AS_STRING`` is defined.  Compare
  ``std::string`` or ``std::string_view`` values.
* ``&&`` and ``||`` inside ``CHECK`` are rejected at compile time
  (``DOCTEST_FORBIT_EXPRESSION``); compute a named ``bool`` first and describe
  it with ``INFO``.
* Assertion operands are decomposed by the macro, so an operand with a side
  effect (``i++``) does not evaluate the way the same expression would
  elsewhere.
* There is no ``CHECK_TRUE`` (use ``CHECK``), no ``CHECK_NEAR`` and no
  ``CHECK_DOUBLE_EQ``.  Floating-point assertions therefore compare values
  which are exactly representable, with ``==``.
* There is no ``CONSTEXPR_CHECK`` either (measured: doctest 2.5.3 has no such
  macro, a test which names it fails to compile).  A fact which holds at
  compile time is asserted with ``static_assert``, and the same expression is
  repeated as ``CHECK`` only where a run-time value needs it.
* There is no ``SKIP()``.  A skipped case prints ``MESSAGE("SKIPPED: ...")``
  and returns - which the summary then counts as *passed*, which is exactly
  why a suite which skips entirely must not be registered with
  :program:`ctest`.
* ``INFO`` is evaluated lazily, at the assertion which fails.  Naming a
  temporary or an object which is out of scope by then prints whatever those
  bytes happen to hold; the failure message of a protocol test should render
  the whole answer through a helper which never indexes an empty container.
* Read an answer through bound-checked accessors rather than ``answer[0]`` or
  ``answer.back()``: indexing an empty answer is undefined behaviour, and it
  happens precisely when the peer hangs up early - the situation a protocol
  test exists for.
* Inside a callback, use ``FAIL_CHECK``, not ``FAIL``: the latter reports by
  throwing, and an exception which crosses a C callback is not a test failure
  but a crash.
* ``std::get_nested_exception()`` is not available in the libstdc++ of the
  development shell; rethrow nested exceptions with
  ``std::rethrow_if_nested()``.
* A member of a class template is compiled only where it is instantiated, so
  a broken one can live in the tree indefinitely: ``HugeArray`` compares its
  ``std::span`` member with ``nullptr`` in ``operator==`` and
  ``operator!=``, and its move constructor assigns ``nullptr`` to that
  member, and C++20 has neither comparison nor such an assignment.  The
  ``mpd`` executable builds because nothing instantiates them.  A test which
  names one finds out on the spot - then the finding belongs to the commit
  message and to ``PLAN.md``, not to a ``static_assert`` which would not
  compile either.
* ``std::chrono`` units do not convert in brace initialisation: a
  ``microseconds`` built from a nanosecond count compiles and holds a wrong
  duration, while ``duration_cast`` truncates towards zero.  Convert
  explicitly and state the unit in the expected value.
* Count answer lines by exact match, not by prefix: ``commands`` lists
  ``clear``, ``clearerror`` and ``cleartagid`` side by side, and the tag list
  holds ``Artist`` next to ``ArtistSort``, so a prefix count finds two where
  the server named one.

Measure, do not assume
**********************

Every expectation about server behaviour in ``test-live`` was measured
against a running instance before it was written, including the ones which
contradict a reasonable guess: an absolute path is refused with
``ACK [4@0] ... Access to local files via TCP is not allowed`` even on a unix
socket, and a nested ``command_list_begin`` aborts the list only up to the
first ``command_list_end``, leaving the outer terminator to be parsed as a
stand-alone command whose ``ACK`` the client reads one reply later.

Likewise, a new suite is committed only after it has been shown to fail:
production code is mutated (an error message reworded, an ``ACK`` code
changed), the suite must go red, and the mutation is reverted.  A suite which
has never been red proves nothing about what it covers.
