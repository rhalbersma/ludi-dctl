//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_SEARCH_LIMITS_HPP
#define LUDI_DCTL_DETAIL_SEARCH_LIMITS_HPP

#include <atomic>     // atomic, memory_order_relaxed
#include <chrono>     // milliseconds, seconds, steady_clock
#include <cstddef>    // size_t
#include <limits>     // numeric_limits
#include <stop_token> // stop_token
#include <utility>    // move

namespace ludi::dctl {

// How far a search may go: whichever of the limits it comes to first. Without any, it goes on until it is told to stop.
struct limits
{
        static constexpr auto max_depth = 100;

        // Some thirty years: longer than any search, and short enough to compare with a clock that counts nanoseconds.
        static constexpr auto max_time = std::chrono::seconds(1'000'000'000);

        int depth                      = max_depth;
        std::size_t nodes              = std::numeric_limits<std::size_t>::max();
        std::chrono::milliseconds time = max_time;

        [[nodiscard]] friend auto operator==(limits const&, limits const&) -> bool = default;
};

// Tells a search at each of its nodes whether to stop. It does as soon as it is asked to, and at its limits. While it ponders, on
// the move that the other side is expected to play, there are no limits: its own time begins with the end of that.
class stopper
{
        using clock = std::chrono::steady_clock;

        // A clock takes longer to read than a node to search.
        static constexpr auto nodes_per_look = 1024UZ;

        std::stop_token m_ending;
        limits m_limits;
        std::atomic<bool> const* m_is_pondering;
        clock::time_point m_start = clock::now();

public:
        [[nodiscard]] stopper(std::stop_token ending, limits const& l, std::atomic<bool> const* is_pondering = nullptr)
                : m_ending(std::move(ending))
                , m_limits(l)
                , m_is_pondering(is_pondering)
        {}

        [[nodiscard]] auto operator()(std::size_t nodes)
                -> bool
        {
                if (m_ending.stop_requested()) {
                        return true;
                }
                if (nodes % nodes_per_look != 0 and nodes < m_limits.nodes) {
                        return false;
                }
                auto const now = clock::now();
                if (m_is_pondering != nullptr and m_is_pondering->load(std::memory_order_relaxed)) {
                        m_start = now;
                        return false;
                }
                return nodes >= m_limits.nodes or now - m_start >= m_limits.time;
        }
};

} // namespace ludi::dctl

#endif // LUDI_DCTL_DETAIL_SEARCH_LIMITS_HPP
