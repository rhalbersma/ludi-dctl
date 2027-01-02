//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#include "mailbox.hpp"          // mailbox
#include <ludi/dctl/ui/cb.hpp>  // board, games, host, move, reply_size, response, result, session
#include <ludi/dctl/ui/hub.hpp> // bridge
#include <cstddef>              // size_t
#include <cstdio>               // fflush, stderr, stdout
#include <cstdlib>              // EXIT_FAILURE, EXIT_SUCCESS
#include <exception>            // exception
#include <format>               // format
#include <functional>           // function
#include <iostream>             // cin
#include <optional>             // optional
#include <print>                // println
#include <span>                 // span
#include <stdexcept>            // runtime_error
#include <string>               // getline, string
#include <string_view>          // string_view
#include <thread>               // jthread
#include <utility>              // move
#include <variant>              // variant

#ifdef _WIN32
#include <array>   // array
#include <cstdlib> // strtoul
#include <vector>  // vector
// The SDK and MinGW do not spell it alike.
#ifdef _MSC_VER
#include <Windows.h> // FreeLibrary, GetProcAddress, GetStdHandle, HMODULE, LoadLibraryA, SetStdHandle
#else
#include <windows.h> // FreeLibrary, GetProcAddress, GetStdHandle, HMODULE, LoadLibraryA, SetStdHandle
#endif
#define LUDI_DCTL_CB_CALL __stdcall
#else
#include <dlfcn.h> // dlclose, dlopen, dlsym
#define LUDI_DCTL_CB_CALL
#endif

namespace {

namespace cb  = ludi::dctl::cb;
namespace hub = ludi::dctl::hub;

// A library that stays for as long as this does.
class library
{
#ifdef _WIN32
        HMODULE m_handle;
#else
        void* m_handle;
#endif

public:
        explicit library(std::string const& file)
#ifdef _WIN32
                : m_handle(LoadLibraryA(file.c_str()))
#else
                : m_handle(dlopen(file.c_str(), RTLD_NOW))
#endif
        {
                if (m_handle == nullptr) {
                        throw std::runtime_error(std::format("cannot load {}", file));
                }
        }

        template<class Function>
        [[nodiscard]] auto find(char const* name) const
                -> Function*
        {
#ifdef _WIN32
                auto* const f = reinterpret_cast<void*>(GetProcAddress(m_handle, name)); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): as dlsym has it
#else
                auto* const f = dlsym(m_handle, name);
#endif
                if (f == nullptr) {
                        throw std::runtime_error(std::format("the library has no function {}", name));
                }
                return reinterpret_cast<Function*>(f); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): there is no other way
        }

        ~library()
        {
#ifdef _WIN32
                FreeLibrary(m_handle);
#else
                dlclose(m_handle);
#endif
        }

        library(library const&)                    = delete;
        library(library&&)                         = delete;
        auto operator=(library const&) -> library& = delete;
        auto operator=(library&&) -> library&      = delete;
};

#ifdef _WIN32
// Engines keep their settings in the registry, below the key of the user, where two copies of one engine would change those of
// each other, and where a match would change those that the user has in CheckerBoard. As long as this exists, this process has a
// key of its own instead, in which each engine finds no settings and starts with its own defaults.
class own_settings
{
        static constexpr auto parent = "Software\\ludi-dctl\\cb_to_hub_bridge";

        std::string m_name;

        static void check(LSTATUS status)
        {
                if (status != ERROR_SUCCESS) {
                        throw std::runtime_error(std::format("cannot keep the settings of the engine apart: error {} of the registry", status));
                }
        }

        [[nodiscard]] static auto path(std::string_view name)
                -> std::string
        {
                return std::format("{}\\{}", parent, name);
        }

        // Of processes that were ended before they could do so themselves.
        static void clean_up()
        {
                HKEY key = nullptr;
                if (RegOpenKeyExA(HKEY_CURRENT_USER, parent, 0, KEY_READ, &key) != ERROR_SUCCESS) {
                        return;
                }
                auto names = std::vector<std::string>();
                auto name  = std::array<char, 256>();
                for (auto i = DWORD{0}; RegEnumKeyA(key, i, name.data(), static_cast<DWORD>(name.size())) == ERROR_SUCCESS; ++i) {
                        names.emplace_back(name.data());
                }
                RegCloseKey(key);
                for (auto const& n : names) {
                        auto* const process = OpenProcess(SYNCHRONIZE, FALSE, std::strtoul(n.c_str(), nullptr, 10));
                        if (process != nullptr) {
                                CloseHandle(process);
                        } else if (GetLastError() == ERROR_INVALID_PARAMETER) {
                                RegDeleteTreeA(HKEY_CURRENT_USER, path(n).c_str());
                        }
                }
        }

public:
        own_settings()
                : m_name(path(std::format("{}", GetCurrentProcessId())))
        {
                clean_up();
                RegDeleteTreeA(HKEY_CURRENT_USER, m_name.c_str());
                HKEY key = nullptr;
                check(RegCreateKeyExA(HKEY_CURRENT_USER, m_name.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &key, nullptr));
                auto const status = RegOverridePredefKey(HKEY_CURRENT_USER, key);
                RegCloseKey(key);
                check(status);
        }

        ~own_settings()
        {
                RegOverridePredefKey(HKEY_CURRENT_USER, nullptr);
                RegDeleteTreeA(HKEY_CURRENT_USER, m_name.c_str());
        }

        own_settings(own_settings const&)                    = delete;
        own_settings(own_settings&&)                         = delete;
        auto operator=(own_settings const&) -> own_settings& = delete;
        auto operator=(own_settings&&) -> own_settings&      = delete;
};
#endif

// The functions that CheckerBoard calls in an engine.
class plugin
{
        using getmove_type       = auto LUDI_DCTL_CB_CALL(cb::board*, int, double, char*, int*, int, int, cb::move*) -> int;
        using enginecommand_type = auto LUDI_DCTL_CB_CALL(char const*, char*) -> int;

        library m_library;
        getmove_type* m_getmove;
        enginecommand_type* m_enginecommand;

public:
        explicit plugin(std::string const& file)
                : m_library(file)
                , m_getmove(m_library.find<getmove_type>("getmove"))
                , m_enginecommand(m_library.find<enginecommand_type>("enginecommand"))
        {}

        [[nodiscard]] auto get_move(cb::board& squares, int to_move, double seconds, std::span<char> status, int& play_now, int info, int more_info, cb::move& m)
                -> cb::result
        {
                return static_cast<cb::result>(m_getmove(&squares, to_move, seconds, status.data(), &play_now, info, more_info, &m));
        }

        [[nodiscard]] auto command(std::string_view text, std::span<char> reply)
                -> bool
        {
                return m_enginecommand(std::string(text).c_str(), reply.data()) != 0;
        }
};

// Has a thread of its own for each search, one after the other.
class runner
{
        std::jthread m_thread;

public:
        void run(std::function<void()> f)
        {
                m_thread = std::jthread(std::move(f));
        }
};

using news = std::variant<std::string, cb::response>;

// The standard input, together with what the engine has found, and the standard output.
class channel
{
        mailbox<news>* m_inbox;
        std::jthread m_reader;

        void read()
        {
                // The last line is quit, after which nobody would end a wait for more.
                for (std::string text; not text.starts_with("quit") and std::getline(std::cin, text);) {
                        m_inbox->push(text);
                }
                m_inbox->close();
        }

public:
        explicit channel(mailbox<news>* inbox)
                : m_inbox(inbox)
                , m_reader([this] -> void { read(); })
        {}

        [[nodiscard]] auto receive()
                -> std::optional<news>
        {
                return m_inbox->receive();
        }

        static void send(std::string_view text)
        {
                std::println("{}", text);
                std::fflush(stdout);
        }
};

} // namespace

// An engine for a program that speaks Hub, made out of one for CheckerBoard. It is to start in the folder of CheckerBoard, where
// the engines look for their files. GAME is for an engine that says it plays another one, such as brazilian. Each start is with the defaults of the engine, whatever its settings in CheckerBoard are.
// NOLINTNEXTLINE(bugprone-exception-escape): an error in reporting an error may end the program
auto main(int argc, char* argv[]) -> int
{
        namespace games = cb::games;

        auto const args = std::span(argv, static_cast<std::size_t>(argc));
        if (args.size() != 2 and args.size() != 3) {
                std::println(stderr, "usage: cb_to_hub_bridge LIBRARY [GAME]");
                return EXIT_FAILURE;
        }
        try {
#ifdef _WIN32
                // Some engines print what they do, which would end up between the lines of Hub.
                SetStdHandle(STD_OUTPUT_HANDLE, GetStdHandle(STD_ERROR_HANDLE));
                auto const settings = own_settings();
#endif
                using host = cb::host<plugin, runner, mailbox<news>>;

                auto inbox = mailbox<news>();
                auto p     = plugin(args[1]);
                auto h     = host(&p, &inbox, args.size() == 3 ? std::optional<std::string>(args[2]) : std::nullopt);
                auto c     = channel(&inbox);
                hub::bridge<channel, host, cb::session, games::checkers, games::suicide, games::kingscourt, games::italian, games::pool, games::spanish, games::russian, games::russian_giveaway, games::brazilian, games::czech, games::thai>(&c, &h).run();
                return EXIT_SUCCESS;
        } catch (std::exception const& e) {
                // The program that speaks Hub shows it to its user.
                std::println("error message={}", hub::quoted(e.what()));
                return EXIT_FAILURE;
        }
}
