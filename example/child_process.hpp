//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_CHILD_PROCESS_HPP
#define EXAMPLE_CHILD_PROCESS_HPP

#include <chrono>       // milliseconds
#include <cstddef>      // size_t
#include <filesystem>   // path
#include <optional>     // nullopt, optional
#include <stdexcept>    // runtime_error
#include <string>       // string, wstring
#include <string_view>  // string_view
#include <system_error> // error_code, generic_category, system_category
#include <vector>       // vector
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _MSC_VER
#include <Windows.h> // as the SDK spells it
#else
#include <windows.h> // as MinGW does
#endif
#else
#include <algorithm>  // max
#include <array>      // array
#include <cerrno>     // errno
#include <csignal>    // SIGKILL, SIGPIPE, SIG_IGN, kill, sigaddset, sigemptyset, signal, sigset_t
#include <fcntl.h>    // FD_CLOEXEC, F_SETFD, fcntl
#include <spawn.h>    // posix_spawnp
#include <sys/wait.h> // WNOHANG, waitpid
#include <thread>     // sleep_for
#include <unistd.h>   // STDIN_FILENO, STDOUT_FILENO, close, environ, execvp, pid_t, pipe, read, ssize_t, write
#ifdef __APPLE__
#include <Availability.h> // __MAC_OS_X_VERSION_MIN_REQUIRED
#include <crt_externs.h>  // _NSGetEnviron
#endif
#endif

namespace processes {

#ifdef _WIN32
[[noreturn]] inline void fail(std::string const& what)
{
        auto const code = std::error_code(static_cast<int>(GetLastError()), std::system_category());
        throw std::runtime_error(what + ": " + code.message());
}

// As CommandLineToArgvW takes it apart again.
[[nodiscard]] inline auto quoted(std::wstring const& argument)
        -> std::wstring
{
        if (not argument.empty() and argument.find_first_of(L" \t\"") == std::wstring::npos) {
                return argument;
        }
        auto text        = std::wstring(L"\"");
        auto backslashes = std::size_t(0);
        for (auto const c : argument) {
                if (c == L'\\') {
                        ++backslashes;
                        continue;
                }
                text.append(c == L'"' ? (2 * backslashes) + 1 : backslashes, L'\\');
                backslashes = 0;
                text += c;
        }
        text.append(2 * backslashes, L'\\');
        return text + L'"';
}

[[nodiscard]] inline auto command_line(std::filesystem::path const& command, std::vector<std::filesystem::path> const& arguments)
        -> std::wstring
{
        auto line = quoted(command.native());
        for (auto const& a : arguments) {
                line += L' ' + quoted(a.native());
        }
        return line;
}

// A job that ends with its last handle, and so with this program, however that ends.
[[nodiscard]] inline auto make_job()
        -> HANDLE
{
        auto* const job                         = CreateJobObjectW(nullptr, nullptr);
        auto limits                             = JOBOBJECT_EXTENDED_LIMIT_INFORMATION();
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits));
        return job;
}
#else
[[nodiscard]] inline auto texts_of(std::filesystem::path const& command, std::vector<std::filesystem::path> const& arguments)
        -> std::vector<std::string>
{
        auto texts = std::vector<std::string>{command.string()};
        for (auto const& a : arguments) {
                texts.push_back(a.string());
        }
        return texts;
}

// As the functions of the system want them, with a null pointer behind the last.
[[nodiscard]] inline auto pointers_to(std::vector<std::string>& texts)
        -> std::vector<char*>
{
        auto pointers = std::vector<char*>();
        for (auto& t : texts) {
                pointers.push_back(t.data());
        }
        pointers.push_back(nullptr);
        return pointers;
}

[[noreturn]] inline void fail_to_start(std::filesystem::path const& command, int error)
{
        throw std::runtime_error("cannot start " + command.string() + ": " + std::error_code(error, std::generic_category()).message());
}
#endif

// Another program, which gets lines on its standard input, and of which the standard output is read line by line. Its standard
// error is that of this program. It ends no later than this one.
class child_process
{
#ifdef _WIN32
        using handle = HANDLE;

        [[nodiscard]] static constexpr auto none() noexcept
                -> handle
        {
                return nullptr;
        }

        HANDLE m_job     = nullptr;
        HANDLE m_process = nullptr;

        static void close(HANDLE h)
        {
                CloseHandle(h);
        }
#else
        using handle = int;

        [[nodiscard]] static constexpr auto none() noexcept
                -> handle
        {
                return -1;
        }

        pid_t m_process = -1;

        static void close(int h)
        {
                ::close(h);
        }
#endif

        handle m_input  = none();
        handle m_output = none();
        std::string m_text; // read, but not yet a whole line

        [[nodiscard]] auto read_some(char* data, std::size_t size) const
                -> std::size_t
        {
#ifdef _WIN32
                auto count = DWORD(0);
                return ReadFile(m_output, data, static_cast<DWORD>(size), &count, nullptr) != 0 ? count : 0;
#else
                return static_cast<std::size_t>(std::max<ssize_t>(::read(m_output, data, size), 0));
#endif
        }

public:
        // The command is a path, or else the name of a program that is installed.
        child_process(std::filesystem::path const& command, std::vector<std::filesystem::path> const& arguments, std::filesystem::path const& directory)
        {
#ifdef _WIN32
                auto inheritable = SECURITY_ATTRIBUTES{.nLength = sizeof(SECURITY_ATTRIBUTES), .lpSecurityDescriptor = nullptr, .bInheritHandle = TRUE};
                auto its_input   = HANDLE();
                auto its_output  = HANDLE();
                if (CreatePipe(&its_input, &m_input, &inheritable, 0) == 0 or CreatePipe(&m_output, &its_output, &inheritable, 0) == 0) {
                        fail("no pipe");
                }
                SetHandleInformation(m_input, HANDLE_FLAG_INHERIT, 0);
                SetHandleInformation(m_output, HANDLE_FLAG_INHERIT, 0);

                m_job              = make_job();
                auto line          = command_line(command, arguments);
                auto startup       = STARTUPINFOW();
                startup.cb         = sizeof(startup);
                startup.dwFlags    = STARTF_USESTDHANDLES;
                startup.hStdInput  = its_input;
                startup.hStdOutput = its_output;
                startup.hStdError  = GetStdHandle(STD_ERROR_HANDLE);
                auto process       = PROCESS_INFORMATION();
                auto const started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, directory.c_str(), &startup, &process);
                auto const error   = GetLastError();
                close(its_input);
                close(its_output);
                if (started == 0) {
                        SetLastError(error);
                        fail("cannot start " + command.string());
                }
                AssignProcessToJobObject(m_job, process.hProcess);
                ResumeThread(process.hThread);
                close(process.hThread);
                m_process = process.hProcess;
#else
                auto input  = std::array<int, 2>();
                auto output = std::array<int, 2>();
                if (::pipe(input.data()) != 0) {
                        throw std::runtime_error("no pipe");
                }
                if (::pipe(output.data()) != 0) {
                        close(input[0]);
                        close(input[1]);
                        throw std::runtime_error("no pipe");
                }
                m_input  = input[1];
                m_output = output[0];
                for (auto const h : {input[0], input[1], output[0], output[1]}) {
                        ::fcntl(h, F_SETFD, FD_CLOEXEC);
                }
                auto texts      = texts_of(command, arguments);
                auto const argv = pointers_to(texts);

                // A program that is gone is noticed when its output ends, and not by writing to it.
                std::signal(SIGPIPE, SIG_IGN);
                auto signals = sigset_t();
                sigemptyset(&signals); // on macOS these two are macros
                sigaddset(&signals, SIGPIPE);

                auto attributes = posix_spawnattr_t();
                ::posix_spawnattr_init(&attributes);
                ::posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGDEF); // what it starts ends with it
                ::posix_spawnattr_setsigdefault(&attributes, &signals);
                auto actions = posix_spawn_file_actions_t();
                ::posix_spawn_file_actions_init(&actions);
                ::posix_spawn_file_actions_adddup2(&actions, input[0], STDIN_FILENO);
                ::posix_spawn_file_actions_adddup2(&actions, output[1], STDOUT_FILENO);
#if defined(__APPLE__) and __MAC_OS_X_VERSION_MIN_REQUIRED >= 260000
                ::posix_spawn_file_actions_addchdir(&actions, directory.c_str());
#else
                ::posix_spawn_file_actions_addchdir_np(&actions, directory.c_str());
#endif
#ifdef __APPLE__
                auto* const environ = *::_NSGetEnviron();
#endif
                auto const error = ::posix_spawnp(&m_process, argv.front(), &actions, &attributes, argv.data(), environ);
                ::posix_spawn_file_actions_destroy(&actions);
                ::posix_spawnattr_destroy(&attributes);
                close(input[0]);
                close(output[1]);
                if (error != 0) {
                        close(m_input);
                        close(m_output);
                        fail_to_start(command, error);
                }
#endif
        }

        ~child_process()
        {
                close_input();
                close(m_output);
#ifdef _WIN32
                close(m_process);
                close(m_job);
#else
                ::waitpid(m_process, nullptr, 0);
#endif
        }

        child_process(child_process const&)                    = delete;
        child_process(child_process&&)                         = delete;
        auto operator=(child_process const&) -> child_process& = delete;
        auto operator=(child_process&&) -> child_process&      = delete;

        void send(std::string_view line) const
        {
                auto const text = std::string(line) + '\n';
                for (auto rest = std::string_view(text); m_input != none() and not rest.empty();) {
#ifdef _WIN32
                        auto count = DWORD(0);
                        if (WriteFile(m_input, rest.data(), static_cast<DWORD>(rest.size()), &count, nullptr) == 0) {
                                return;
                        }
#else
                        auto const count = ::write(m_input, rest.data(), rest.size());
                        if (count < 0) {
                                return;
                        }
#endif
                        rest.remove_prefix(static_cast<std::size_t>(count));
                }
        }

        // Some engines do not end before there is nothing more to read.
        void close_input()
        {
                if (m_input != none()) {
                        close(m_input);
                        m_input = none();
                }
        }

        // The next line that the program writes, or none after the last one.
        [[nodiscard]] auto receive()
                -> std::optional<std::string>
        {
                constexpr auto size = 4096UZ;
                while (true) {
                        if (auto const end = m_text.find('\n'); end != std::string::npos) {
                                auto line = m_text.substr(0, end);
                                m_text.erase(0, end + 1);
                                if (line.ends_with('\r')) {
                                        line.pop_back();
                                }
                                return line;
                        }
                        auto const old = m_text.size();
                        m_text.resize(old + size);
                        auto const count = read_some(m_text.data() + old, size);
                        m_text.resize(old + count);
                        if (count == 0) {
                                return std::nullopt;
                        }
                }
        }

        // Ends it, if it did not end by itself in this time.
        void end(std::chrono::milliseconds time) const
        {
#ifdef _WIN32
                if (WaitForSingleObject(m_process, static_cast<DWORD>(time.count())) != WAIT_OBJECT_0) {
                        TerminateJobObject(m_job, 1);
                }
#else
                constexpr auto step = std::chrono::milliseconds(10);
                for (auto waited = std::chrono::milliseconds(0); waited < time; waited += step) {
                        if (::waitpid(m_process, nullptr, WNOHANG) != 0) {
                                return;
                        }
                        std::this_thread::sleep_for(step);
                }
                ::kill(-m_process, SIGKILL);
#endif
        }
};

// Has another program do all that is left, with the input and the output of this one. Returns its exit status, if this program is
// still there by then.
[[nodiscard]] inline auto run_instead(std::filesystem::path const& command, std::vector<std::filesystem::path> const& arguments)
        -> int
{
#ifdef _WIN32
        auto startup       = STARTUPINFOW();
        startup.cb         = sizeof(startup);
        startup.dwFlags    = STARTF_USESTDHANDLES;
        startup.hStdInput  = GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        startup.hStdError  = GetStdHandle(STD_ERROR_HANDLE);
        for (auto* const h : {startup.hStdInput, startup.hStdOutput, startup.hStdError}) {
                SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);
        }
        auto* const job = make_job(); // of which this program never closes the handle
        auto line       = command_line(command, arguments);
        auto process    = PROCESS_INFORMATION();
        if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr, &startup, &process) == 0) {
                fail("cannot start " + command.string());
        }
        AssignProcessToJobObject(job, process.hProcess);
        ResumeThread(process.hThread);
        WaitForSingleObject(process.hProcess, INFINITE);
        auto status = DWORD(1);
        GetExitCodeProcess(process.hProcess, &status);
        return static_cast<int>(status);
#else
        auto texts      = texts_of(command, arguments);
        auto const argv = pointers_to(texts);
        ::execvp(argv.front(), argv.data());
        fail_to_start(command, errno);
#endif
}

} // namespace processes

#endif // EXAMPLE_CHILD_PROCESS_HPP
