//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

#ifndef LUDI_DCTL_DETAIL_UI_DXP_CONNECTION_HPP
#define LUDI_DCTL_DETAIL_UI_DXP_CONNECTION_HPP

#include <concepts>    // same_as
#include <optional>    // optional
#include <string>      // string
#include <string_view> // string_view

// How the messages of layer 2 go to and from the other side, whatever they say. The protocol has two ways: SOCKET and NULMODEM.
// http://www.mesander.nl/damexchange/edxplg1.htm
namespace ludi::dctl::dxp::inline layer1 {

// Receive waits for the next message, and returns none once there will be no more; poll returns one only if it is there already, and
// is_closed tells whether there will be another.
// What marks the end of a message on its way is not part of it.
template<class T>
concept connection = requires (T& t, std::string_view text) {
        { t.receive() } -> std::same_as<std::optional<std::string>>;
        { t.poll() } -> std::same_as<std::optional<std::string>>;
        { t.is_closed() } -> std::same_as<bool>;
        t.send(text);
};

} // namespace ludi::dctl::dxp::inline layer1

#endif // LUDI_DCTL_DETAIL_UI_DXP_CONNECTION_HPP
