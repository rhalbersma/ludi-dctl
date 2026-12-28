//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef EXAMPLE_CB_WORKER_HPP
#define EXAMPLE_CB_WORKER_HPP

#include <functional> // function
#include <utility>    // move

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifdef _MSC_VER
#include <Windows.h> // as the SDK spells it
#else
#include <windows.h> // as MinGW does
#endif
#include <memory>     // make_unique, unique_ptr
#include <stop_token> // stop_source, stop_token
#else
#include <stop_token> // stop_token
#include <thread>     // jthread
#endif

// Does one thing at a time in a thread of its own, until it is told to stop.
//
// CheckerBoard may unload this library at any time. While a library of Windows leaves, no thread can end, so that waiting for
// one then would take forever. Instead, a thread there keeps the library loaded until it is done.
class worker
{
public:
        using task = std::function<void(std::stop_token)>;

#ifdef _WIN32

private:
        struct job
        {
                task what;
                std::stop_token ending;
                HMODULE library = nullptr;
        };

        std::stop_source m_ending;

        static auto WINAPI run(void* p) -> DWORD
        {
                auto library = HMODULE();
                {
                        auto const j = std::unique_ptr<job>(static_cast<job*>(p));
                        library      = j->library;
                        j->what(j->ending);
                }
                FreeLibraryAndExitThread(library, 0);
        }

public:
        void stop()
        {
                m_ending.request_stop();
        }

        // Without a thread, the task is not done.
        void start(task t)
        {
                stop();
                m_ending = std::stop_source();
                auto j   = std::make_unique<job>(std::move(t), m_ending.get_token());
                if (not GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&run), &j->library)) { // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): what the function asks for
                        return;
                }
                auto* const thread = CreateThread(nullptr, 0, run, j.get(), 0, nullptr);
                if (thread == nullptr) {
                        FreeLibrary(j->library);
                        return;
                }
                static_cast<void>(j.release()); // which the thread has now
                CloseHandle(thread);
        }

#else

private:
        std::jthread m_thread;

public:
        void stop()
        {
                m_thread.request_stop();
        }

        void start(task t)
        {
                m_thread = std::jthread(); // which waits for the last one, before there is another
                m_thread = std::jthread(std::move(t));
        }

#endif
};

#endif // EXAMPLE_CB_WORKER_HPP
