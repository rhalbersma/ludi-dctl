//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

// Counts below one move of a position at a time, on a thread of its own.

// What arrives while the module loads.
const early = [];
self.onmessage = (message) => early.push(message);

const { Game } = await (await import("./dref.mjs")).default();

function count({ data: { variant, fen, move, depth, everyOrder } }) {
    const game = new Game(variant);
    game.setFen(fen);
    self.postMessage({ move, count: game.perft(move, depth, everyOrder) });
    game.delete();
}

self.onmessage = count;
early.forEach(count);
