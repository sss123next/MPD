// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

/*
 * Live protocol suite: this talks to a running mpd over the wire, so it is
 * the only part of the test set which compares what our own code sends
 * against what a server actually answers.
 *
 * No MPD library is linked here on purpose.  Reusing src/protocol or
 * src/net would let a bug in our parser hide a bug in our server, which is
 * exactly the pair this suite exists to separate.
 *
 * Gating (the contract is declared in test/CMakeLists.txt):
 *   MPD_TEST_MPD        - "/path/to/socket" or "host:port"; unset makes every
 *                         case in this file skip itself
 *   MPD_TEST_MPD_MUTATE - also run the cases which change server state; set
 *                         it only against a disposable instance
 *
 * Every expectation below was measured against a disposable mpd (0.25.0) on
 * a unix socket, not copied from the protocol documentation.  Where the
 * measurement disagreed with what one would assume, the comment says so.
 */

#include <doctest/doctest.h>

#include <charconv>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <netdb.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

using std::string_view;

namespace {

[[gnu::pure]] [[gnu::nonnull]]
static bool
StartsWith(string_view haystack, string_view prefix) noexcept
{
	return haystack.size() >= prefix.size()
		&& haystack.compare(0, prefix.size(), prefix) == 0;
}

/** The wire address to talk to, empty when no live mpd was requested. */
[[gnu::pure]]
static string_view
LiveAddress() noexcept
{
	const char *const env = getenv("MPD_TEST_MPD");
	if (env == nullptr)
		return {};

	return env;
}

[[gnu::pure]]
static bool
MutationAllowed() noexcept
{
	const char *const env = getenv("MPD_TEST_MPD_MUTATE");
	if (env == nullptr)
		return false;

	const string_view value{env};
	const bool denies = value.empty() || value == "0" || value == "no";
	return !denies;
}

/**
 * Both gates print why a case did not run: a case which returns silently is
 * indistinguishable from a case which passed, and that is how a live suite
 * rots into decoration.
 */
[[gnu::pure]]
static bool
HaveLiveServer()
{
	if (!LiveAddress().empty())
		return true;

	MESSAGE("SKIPPED: MPD_TEST_MPD is unset, there is no mpd to talk to");
	return false;
}

[[gnu::pure]]
static bool
HaveDisposableServer()
{
	if (!MutationAllowed()) {
		MESSAGE("SKIPPED: MPD_TEST_MPD_MUTATE is unset, the server "
			"state must not be touched");
		return false;
	}

	return HaveLiveServer();
}

/**
 * Client of one mpd connection, speaking the protocol with raw sockets.
 */
class LiveClient final {
	std::string buffer;
	int fd = -1;

public:
	std::optional<std::string> greeting;

	LiveClient() noexcept = default;

	~LiveClient() noexcept {
		Close();
	}

	LiveClient(const LiveClient &) = delete;
	LiveClient &operator=(const LiveClient &) = delete;

	void
	Close() noexcept {
		if (fd >= 0)
			::close(fd);
		fd = -1;
	}

	void
	Connect(string_view address)
	{
		const std::string destination{address};
		if (destination.empty())
			throw std::invalid_argument{"empty MPD_TEST_MPD"};

		const bool is_socket_path = destination.front() == '/';
		if (is_socket_path)
			ConnectUnix(destination); else
			ConnectInet(destination);

		greeting = ReadLine();
	}

	[[gnu::pure]]
	bool IsOpen() const noexcept {
		return fd >= 0;
	}

	/** One protocol line; nullopt once the server closed the connection. */
	std::optional<std::string>
	ReadLine()
	{
		for (;;) {
			const std::size_t eol = buffer.find('\n');
			if (eol != std::string::npos) {
				std::string line = buffer.substr(0, eol);
				buffer.erase(0, eol + 1);
				if (!line.empty() && line.back() == '\r')
					line.pop_back();
				return line;
			}

			char payload[4096];
			const ssize_t read = ::recv(fd, payload, sizeof(payload),
						    0);
			if (read == 0)
				return {};

			if (read < 0) {
				if (errno == EINTR)
					continue;

				throw std::runtime_error{
					std::string{"recv failed: "}
					+ std::strerror(errno)};
			}

			buffer.append(payload, (std::size_t)read);
		}
	}

	void
	Send(string_view payload)
	{
		std::string bytes{payload};
		if (::send(fd, bytes.data(), bytes.size(), 0) < 0)
			throw std::runtime_error{
				std::string{"send failed: "}
				+ std::strerror(errno)};
	}

	/** Everything up to and including the next OK or ACK. */
	std::vector<std::string>
	UntilPrompt()
	{
		std::vector<std::string> lines;
		for (;;) {
			const auto line = ReadLine();
			if (!line.has_value())
				/* the connection ended without a prompt */
				return lines;

			lines.push_back(*line);
			const bool prompted = StartsWith(*line, "OK")
				|| StartsWith(*line, "ACK");
			if (prompted)
				return lines;
		}
	}

	std::vector<std::string>
	Ask(string_view command)
	{
		Send(command);
		return UntilPrompt();
	}

	/**
	 * True when the server keeps its mouth shut for the whole timeout -
	 * which is how one asserts that mpd deliberately did not answer.
	 */
	bool
	WaitsSilently(unsigned timeout_ms)
	{
		pollfd pfd{fd, POLLIN, 0};
		for (;;) {
			const int ready = ::poll(std::addressof(pfd), 1,
						 (int)timeout_ms);
			if (ready < 0 && errno == EINTR)
				continue;

			return ready == 0;
		}
	}

	/**
	 * Lines which arrive until the server goes quiet for timeout_ms.
	 * Necessary because mpd answers every line it was fed, and a rejected
	 * command list leaves lines it still has to answer - reading only up to
	 * the first prompt would hide them and make a broken connection look
	 * healthy.
	 */
	std::vector<std::string>
	ReadUntilQuiet(unsigned timeout_ms)
	{
		std::vector<std::string> lines;
		for (;;) {
			if (buffer.find('\n') == std::string::npos) {
				pollfd pfd{fd, POLLIN, 0};
				const int ready = ::poll(std::addressof(pfd),
							 1, (int)timeout_ms);
				if (ready < 0 && errno == EINTR)
					continue;

				if (ready == 0)
					return lines;
			}

			const auto line = ReadLine();
			if (!line.has_value())
				return lines;

			lines.push_back(*line);
		}
	}

private:
	void
	ConnectUnix(const std::string &path)
	{
		sockaddr_un address{};
		address.sun_family = AF_UNIX;
		if (path.size() >= sizeof(address.sun_path))
			throw std::invalid_argument{"socket path too long"};

		std::memcpy(address.sun_path, path.c_str(), path.size() + 1);

		OpenAndConnect(AF_UNIX, (const struct sockaddr *)&address,
			       sizeof(address));
	}

	void
	ConnectInet(const std::string &destination)
	{
		const std::size_t colon = destination.rfind(':');
		if (colon == std::string::npos)
			throw std::invalid_argument{
				"MPD_TEST_MPD must be a socket path or host:port"};

		const std::string host = destination.substr(0, colon);
		const std::string service = destination.substr(colon + 1);

		addrinfo hints{};
		hints.ai_family = AF_UNSPEC;
		hints.ai_socktype = SOCK_STREAM;

		addrinfo *addresses = nullptr;
		const int error = ::getaddrinfo(host.c_str(), service.c_str(),
						std::addressof(hints),
						std::addressof(addresses));
		if (error != 0)
			throw std::runtime_error{
				std::string{"getaddrinfo failed: "}
				+ gai_strerror(error)};

		struct Guard {
			addrinfo *const p;
			~Guard() noexcept { ::freeaddrinfo(p); }
		} guard{addresses};

		for (const addrinfo *i = addresses; i != nullptr;
		     i = i->ai_next)
			if (TryConnect(i->ai_addr, i->ai_addrlen))
				return;

		throw std::runtime_error{"could not connect to " + destination};
	}

	void
	OpenAndConnect(int family, const struct sockaddr *address,
		       socklen_t length)
	{
		fd = ::socket(family, SOCK_STREAM, 0);
		if (fd < 0)
			throw std::runtime_error{
				std::string{"socket failed: "}
				+ std::strerror(errno)};

		if (::connect(fd, address, length) < 0) {
			const int saved = errno;
			Close();
			throw std::runtime_error{
				std::string{"connect failed: "}
				+ std::strerror(saved)};
		}
	}

	bool
	TryConnect(const struct sockaddr *address, socklen_t length)
	{
		const int probe = ::socket(address->sa_family, SOCK_STREAM, 0);
		if (probe < 0)
			return false;

		const bool ok = ::connect(probe, address, length) == 0;
		if (!ok) {
			::close(probe);
			return false;
		}

		fd = probe;
		return true;
	}
};

/** A parsed "ACK [code@index] {command} message" line. */
struct AckLine {
	bool valid = false;
	int code = -1;
	int index = -1;
	std::string command;
	std::string message;
};

[[gnu::pure]]
static AckLine
ParseAck(string_view line)
{
	AckLine ack;

	if (!StartsWith(line, "ACK ["))
		return ack;

	const string_view rest = line.substr(5);
	const std::size_t close_bracket = rest.find(']');
	if (close_bracket == string_view::npos)
		return ack;

	const string_view numbers = rest.substr(0, close_bracket);
	const std::size_t at = numbers.find('@');
	if (at == string_view::npos)
		return ack;

	const auto parse_number = [](string_view text, int &value){
		int parsed;
		const char *const first = text.data();
		const char *const last = first + text.size();
		const std::from_chars_result result =
			std::from_chars(first, last, parsed);
		if (result.ec != std::errc{} || result.ptr != last)
			return false;

		value = parsed;
		return true;
	};

	const bool parsed_code = parse_number(numbers.substr(0, at), ack.code);
	const bool parsed_index = parse_number(numbers.substr(at + 1),
					       ack.index);
	if (!parsed_code || !parsed_index)
		return ack;

	const string_view tail = rest.substr(close_bracket + 1);
	if (!StartsWith(tail, " {"))
		return ack;

	const std::size_t brace = tail.find('}');
	if (brace == string_view::npos)
		return ack;

	ack.command = std::string{tail.substr(2, brace - 2)};

	string_view message = tail.substr(brace + 1);
	if (!message.empty() && message.front() == ' ')
		message = message.substr(1);
	ack.message = std::string{message};

	ack.valid = true;
	return ack;
}

[[gnu::pure]]
static unsigned
CountPrompts(const std::vector<std::string> &lines)
{
	unsigned count = 0;
	for (const auto &line : lines) {
		const bool prompted = StartsWith(line, "OK")
			|| StartsWith(line, "ACK");
		if (prompted)
			++count;
	}

	return count;
}

[[gnu::pure]]
static unsigned
CountWithPrefix(const std::vector<std::string> &lines,
		string_view prefix)
{
	unsigned count = 0;
	for (const auto &line : lines)
		if (StartsWith(line, prefix))
			++count;

	return count;
}

/**
 * Lines equal to text.  Counting by prefix looks harmless and is not: the
 * command list holds both "clear" and "clearerror", the tag list both
 * "Artist" and "ArtistSort", so a prefix count silently returns 2 where the
 * answer names the command exactly once.
 */
[[gnu::pure]]
static unsigned
CountExact(const std::vector<std::string> &lines, string_view text)
{
	const std::string wanted{text};
	unsigned count = 0;
	for (const auto &line : lines)
		if (line == wanted)
			++count;

	return count;
}

/** The value of "key: value" among the answer lines, nullopt when absent. */
[[gnu::pure]]
static std::optional<std::string>
FindField(const std::vector<std::string> &lines, string_view key)
{
	const std::string prefix = std::string{key} + ": ";
	for (const auto &line : lines)
		if (StartsWith(line, prefix))
			return line.substr(prefix.size());

	return {};
}

[[gnu::pure]]
static bool
IsAllDigits(string_view text)
{
	if (text.empty())
		return false;

	for (const char c : text)
		if (c < '0' || c > '9')
			return false;

	return true;
}

/** "0.25.0" - digits separated by exactly two dots. */
[[gnu::pure]]
static bool
LooksLikeVersion(string_view text)
{
	unsigned dots = 0;
	bool digit_seen = false;
	for (const char c : text) {
		if (c == '.') {
			if (!digit_seen)
				return false;

			++dots;
			digit_seen = false;
			continue;
		}

		if (c < '0' || c > '9')
			return false;

		digit_seen = true;
	}

	const bool shaped = dots == 2 && digit_seen;
	return shaped;
}

/**
 * The whole answer on one line, for a failure message which may be produced
 * after the answer turned out to be empty.  INFO is evaluated lazily, so
 * naming answer[0] here would index the empty vector exactly when the test
 * is already failing.
 */
[[gnu::pure]]
static std::string
DumpLines(const std::vector<std::string> &lines)
{
	std::string text;
	for (const auto &line : lines) {
		if (!text.empty())
			text += " | ";
		text += line;
	}

	return text;
}

/* Reading answer[0] or answer.back() without a bound check is undefined
   behaviour exactly in the case which matters - a server which hung up
   early and left nothing to read.  Both accessors below fail the test
   instead, which also aborts the case, as a REQUIRE does. */

static const std::string &
LineAt(const std::vector<std::string> &lines, std::size_t index)
{
	REQUIRE(index < lines.size());
	return lines[index];
}

static const std::string &
FirstLine(const std::vector<std::string> &lines)
{
	return LineAt(lines, 0);
}

static const std::string &
LastLine(const std::vector<std::string> &lines)
{
	REQUIRE(!lines.empty());
	return lines.back();
}

} // anonymous namespace

TEST_CASE("live: the greeting names the protocol version")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	REQUIRE(client.greeting.has_value());
	INFO("greeting=\"" << *client.greeting << "\"");
	CHECK(StartsWith(*client.greeting, "OK MPD "));

	const string_view version = client.greeting->substr(7);
	CHECK(LooksLikeVersion(version));
}

TEST_CASE("live: the command list excludes the list delimiters themselves")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("commands\n");
	CHECK(CountPrompts(answer) == 1U);

	unsigned listed = 0;
	for (const auto &line : answer)
		if (StartsWith(line, "command: "))
			++listed;

	/* Measured 107 on this build; the absolute number moves with the
	   enabled features, so only the order of magnitude is asserted. */
	CHECK(listed > 50U);

	static constexpr string_view expected[] = {
		"add", "clear", "close", "commands", "idle", "listall",
		"listplaylists", "partition", "password", "rm", "status",
		"tagtypes", "update",
	};

	for (const auto name : expected) {
		INFO("expected command=\"" << name << "\"");
		const std::string needle = "command: " + std::string{name};
		/* Exact, not by prefix: this build lists "clear",
		   "clearerror" and "cleartagid" side by side. */
		CHECK(CountExact(answer, needle) == 1U);
	}

	/* command_list_begin is answered but not listed by "commands": the
	   delimiters are parsed by the command-list layer and are therefore
	   not commands a client could be told about. */
	const std::string begin = "command: command_list_begin";
	CHECK(CountExact(answer, begin) == 0U);
}

TEST_CASE("live: an unknown command is refused by name")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("nosuchcommand\n");
	REQUIRE(answer.size() == 1U);
	INFO("answer=\"" << DumpLines(answer) << "\"");
	CHECK(FirstLine(answer)
	      == "ACK [5@0] {} unknown command \"nosuchcommand\"");

	const AckLine ack = ParseAck(FirstLine(answer));
	CHECK(ack.valid);
	CHECK(ack.code == 5);
	CHECK(ack.index == 0);
	CHECK(ack.command.empty());
}

TEST_CASE("live: a rejected command leaves the connection usable")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto unknown = client.Ask("nosuchcommand\n");
	REQUIRE(unknown.size() == 1U);
	CHECK(StartsWith(FirstLine(unknown), "ACK"));

	/* Measured verbatim, including the quote inside the message. */
	const auto unquoted = client.Ask("listall \"/abc\n");
	REQUIRE(unquoted.size() == 1U);
	INFO("unquoted=\"" << DumpLines(unquoted) << "\"");
	CHECK(FirstLine(unquoted) == "ACK [5@0] {} Missing closing '\"'");

	const auto status = client.Ask("status\n");
	CHECK(CountPrompts(status) == 1U);
	CHECK(StartsWith(LastLine(status), "OK"));
}

TEST_CASE("live: an empty command line closes the connection")
{
	if (!HaveLiveServer())
		return;

	/* Measured: neither an empty line nor whitespace-only text is
	   ignored - mpd drops the connection instead of answering. */
	static constexpr string_view payloads[] = {"\n", "   \n", "\t\n"};

	for (const auto payload : payloads) {
		INFO("payload=\"" << payload << "\"");

		LiveClient client;
		client.Connect(LiveAddress());
		REQUIRE(client.greeting.has_value());

		client.Send(payload);
		CHECK_FALSE(client.ReadLine().has_value());
	}
}

TEST_CASE("live: a command is not answered before its newline")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	client.Send("status");
	const bool silent = client.WaitsSilently(300);
	CHECK(silent);

	client.Send("\n");
	const auto answer = client.UntilPrompt();
	CHECK(CountPrompts(answer) == 1U);
	CHECK(StartsWith(LastLine(answer), "OK"));
}

TEST_CASE("live: a command list is closed by exactly one prompt")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask(
		"command_list_begin\ntagtypes\nclearerror\ncommand_list_end\n");

	/* No per-command OK inside a list: one prompt for the whole list. */
	CHECK(CountPrompts(answer) == 1U);
	CHECK(LastLine(answer) == "OK");
	CHECK(CountWithPrefix(answer, "tagtype: ") > 3U);
}

TEST_CASE("live: one unknown command rejects the whole command list")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask(
		"command_list_begin\nclearerror\nnosuchcommand\ntagtypes\n"
		"command_list_end\n");

	REQUIRE(answer.size() == 1U);
	INFO("answer=\"" << DumpLines(answer) << "\"");

	const AckLine ack = ParseAck(FirstLine(answer));
	CHECK(ack.valid);
	CHECK(ack.code == 5);
	/* The index is the number of commands the list managed to accept
	   before the failure, here clearerror. */
	CHECK(ack.index == 1);
	CHECK(ack.command.empty());
	CHECK(ack.message == "unknown command \"nosuchcommand\"");

	/* Nothing from the later tagtypes reached the client, so the list
	   was rejected as a unit rather than partly run. */
	CHECK(CountWithPrefix(answer, "tagtype: ") == 0U);

	const auto afterwards = client.Ask("clearerror\n");
	CHECK(LastLine(afterwards) == "OK");
}

TEST_CASE("live: a command list does not nest inside another one")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask(
		"command_list_begin\ncommand_list_begin\nclearerror\n"
		"command_list_end\ncommand_list_end\n");

	REQUIRE(answer.size() == 1U);
	/* INFO is evaluated lazily, at the assertion which fails - so it must
	   not name an element of a vector which is already destroyed by then;
	   the copy outlives every check in this case. */
	const std::string first = FirstLine(answer);
	INFO("answer=\"" << first << "\"");

	const AckLine ack = ParseAck(first);
	CHECK(ack.valid);
	CHECK(ack.code == 5);
	CHECK(ack.index == 0);
	CHECK(ack.message == "unknown command \"command_list_begin\"");

	/* Measured: the list is dropped up to and including the first
	   "command_list_end" - "clearerror" never runs.  But the terminator
	   which was meant to close the outer list is left in the input buffer
	   and is parsed as a stand-alone command, so a second ACK is still on
	   its way to the client.  Reading only up to the first prompt hides it
	   and makes a desynchronised connection look healthy. */
	const auto leftover = client.ReadUntilQuiet(400);
	REQUIRE(leftover.size() == 1U);
	const AckLine tail = ParseAck(FirstLine(leftover));
	CHECK(tail.valid);
	CHECK(tail.code == 5);
	CHECK(tail.message == "unknown command \"command_list_end\"");
	CHECK(CountExact(leftover, "OK") == 0U);

	/* And the connection is none the worse for it. */
	const auto afterwards = client.Ask("status\n");
	CHECK(StartsWith(LastLine(afterwards), "OK"));
}

TEST_CASE("live: an empty command list is answered with a single prompt")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("command_list_begin\ncommand_list_end\n");
	REQUIRE(!answer.empty());
	CHECK(CountPrompts(answer) == 1U);
	CHECK(LastLine(answer) == "OK");
}

TEST_CASE("live: a command list end without a begin costs that line only")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("command_list_end\n");
	REQUIRE(answer.size() == 1U);
	const AckLine ack = ParseAck(FirstLine(answer));
	CHECK(ack.valid);
	CHECK(ack.code == 5);
	CHECK(ack.message == "unknown command \"command_list_end\"");

	/* The delimiter is unknown at the top level, yet the rejection is
	   limited to that one line: the next command is parsed as usual. */
	const auto afterwards = client.Ask("tagtypes\n");
	CHECK(StartsWith(LastLine(afterwards), "OK"));
	CHECK(CountWithPrefix(afterwards, "tagtype: ") > 3U);
}

TEST_CASE("live: a pipelined unknown command is answered before close bites")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	/* Both lines go out in one write: the ACK must still be delivered
	   before the close takes the connection away. */
	client.Send("nosuchcommand\nclose\n");

	const auto answer = client.UntilPrompt();
	REQUIRE(answer.size() == 1U);
	CHECK(StartsWith(FirstLine(answer), "ACK [5@0]"));
	CHECK_FALSE(client.ReadLine().has_value());
}

TEST_CASE("live: close ends the connection without an answer")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	client.Send("close\n");
	CHECK_FALSE(client.ReadLine().has_value());
}

TEST_CASE("live: status answers without changing anything")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("status\n");
	CHECK(CountPrompts(answer) == 1U);

	/* Deliberately tolerant about the values: this case also runs
	   against a server the user pointed MPD_TEST_MPD at, whose queue is
	   not empty.  The state-dependent numbers live in the mutation
	   cases, which require a disposable instance. */
	const auto state = FindField(answer, "state");
	REQUIRE(state.has_value());
	const bool known_state = *state == "stop" || *state == "play"
		|| *state == "pause";
	INFO("state=\"" << *state << "\"");
	CHECK(known_state);

	const auto length = FindField(answer, "playlistlength");
	REQUIRE(length.has_value());
	INFO("playlistlength=\"" << *length << "\"");
	CHECK(IsAllDigits(*length));

	CHECK(FindField(answer, "partition").has_value());
}

TEST_CASE("live: tag types are listed with the default Artist first")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("tagtypes\n");
	CHECK(CountPrompts(answer) == 1U);
	CHECK(CountWithPrefix(answer, "tagtype: ") > 3U);

	/* Measured 37 tag types, "Artist" first and "ArtistSort" second.  Both
	   are counted exactly: by prefix "Artist" would also match
	   "ArtistSort". */
	CHECK(FirstLine(answer) == "tagtype: Artist");
	CHECK(CountExact(answer, "tagtype: Artist") == 1U);
	CHECK(CountExact(answer, "tagtype: ArtistSort") == 1U);
}

TEST_CASE("live: an idle subscription can be cancelled again")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("idle\nnoidle\n");
	CHECK(CountPrompts(answer) == 1U);
	CHECK(StartsWith(LastLine(answer), "OK"));

	/* idle answers at once when something already changed on this very
	   connection; on a fresh one it reports nothing at all.  Both are
	   correct, so only the shape of what is reported is checked. */
	for (const auto &line : answer) {
		if (!StartsWith(line, "changed: "))
			continue;

		const string_view subsystem = line.substr(9);
		INFO("changed=\"" << subsystem << "\"");
		CHECK(!subsystem.empty());
	}
}

TEST_CASE("live: a partition is selected only by name")
{
	if (!HaveLiveServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto existing = client.Ask("partition \"default\"\n");
	REQUIRE(existing.size() == 1U);
	CHECK(FirstLine(existing) == "OK");

	const auto missing = client.Ask("partition \"no-such-partition\"\n");
	REQUIRE(missing.size() == 1U);
	INFO("missing=\"" << DumpLines(missing) << "\"");

	const AckLine ack = ParseAck(FirstLine(missing));
	CHECK(ack.valid);
	CHECK(ack.command == "partition");
	CHECK(ack.message == "partition does not exist");
}

/* From here on the server state is touched, so a disposable instance is
   required (MPD_TEST_MPD_MUTATE). */

TEST_CASE("live: clear empties the queue")
{
	if (!HaveDisposableServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto cleared = client.Ask("clear\n");
	REQUIRE(cleared.size() == 1U);
	CHECK(FirstLine(cleared) == "OK");

	const auto status = client.Ask("status\n");
	const auto length = FindField(status, "playlistlength");
	REQUIRE(length.has_value());
	CHECK(*length == "0");

	CHECK(FindField(status, "state") == "stop");
}

TEST_CASE("live: removing a queue entry which is not there is a bad name")
{
	if (!HaveDisposableServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	/* clear first: on a non-empty queue "rm \"/0\"" would succeed and
	   the case would assert the opposite of what it means */
	const auto cleared = client.Ask("clear\n");
	REQUIRE(FirstLine(cleared) == "OK");

	const auto removed = client.Ask("rm \"/0\"\n");
	REQUIRE(removed.size() == 1U);
	INFO("removed=\"" << DumpLines(removed) << "\"");

	const AckLine ack = ParseAck(FirstLine(removed));
	CHECK(ack.valid);
	CHECK(ack.code == 2);
	CHECK(ack.command == "rm");
	CHECK(ack.message == "Bad playlist name");
}

TEST_CASE("live: a missing relative path is refused the same way by add and listall")
{
	if (!HaveDisposableServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	static constexpr string_view commands[] = {
		"add \"no-such-file.wav\"\n",
		"listall \"no-such-file.wav\"\n",
	};

	for (const auto command : commands) {
		INFO("command=\"" << command << "\"");

		const auto answer = client.Ask(command);
		REQUIRE(answer.size() == 1U);
		INFO("answer=\"" << DumpLines(answer) << "\"");

		const AckLine ack = ParseAck(FirstLine(answer));
		CHECK(ack.valid);
		CHECK(ack.code == 50);
		CHECK(ack.message == "No such directory");
	}
}

TEST_CASE("live: an absolute path is never taken from the client")
{
	if (!HaveDisposableServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	/* Which rejection comes back depends on the peer credentials the
	   server managed to read for this connection: without them the
	   client counts as unauthenticated and src/client/File.cxx answers
	   with a permission ACK mentioning TCP even on a unix socket; with
	   them the path simply is not under the music directory.  Both
	   outcomes are a refusal, which is the property worth pinning. */
	const auto answer = client.Ask("add \"/etc/passwd\"\n");
	REQUIRE(answer.size() == 1U);
	INFO("answer=\"" << DumpLines(answer) << "\"");

	const AckLine ack = ParseAck(FirstLine(answer));
	CHECK(ack.valid);
	const bool refused = ack.code == 4 || ack.code == 50;
	CHECK(refused);
	CHECK(ack.command == "add");
}

TEST_CASE("live: a password is refused when none is configured")
{
	if (!HaveDisposableServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto answer = client.Ask("password \"hunter2\"\n");
	REQUIRE(answer.size() == 1U);
	INFO("answer=\"" << DumpLines(answer) << "\"");

	const AckLine ack = ParseAck(FirstLine(answer));
	CHECK(ack.valid);
	CHECK(ack.code == 3);
	CHECK(ack.command == "password");
}

TEST_CASE("live: update and rescan each report an update id")
{
	if (!HaveDisposableServer())
		return;

	LiveClient client;
	client.Connect(LiveAddress());

	const auto updated = client.Ask("update\n");
	REQUIRE(updated.size() >= 2U);
	const auto first = FindField(updated, "updating_db");
	REQUIRE(first.has_value());
	INFO("update=\"" << DumpLines(updated) << "\"");
	CHECK(IsAllDigits(*first));

	const auto rescanned = client.Ask("rescan\n");
	REQUIRE(rescanned.size() >= 2U);
	const auto second = FindField(rescanned, "updating_db");
	REQUIRE(second.has_value());
	INFO("rescan=\"" << DumpLines(rescanned) << "\"");
	CHECK(IsAllDigits(*second));

	/* Measured 1 then 2: ids are handed out in increasing order. */
	const int first_id = std::stoi(*first);
	const int second_id = std::stoi(*second);
	CHECK(second_id > first_id);
}
