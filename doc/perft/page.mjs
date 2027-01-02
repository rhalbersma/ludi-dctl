//          Copyright Rein Halbersma 2010-2026.
// Distributed under the Boost Software License, Version 1.0.
//    (See accompanying file LICENSE_1_0.txt or copy at
//          http://www.boost.org/LICENSE_1_0.txt)

// The published counts are those of Ludi-dctl's tests: https://github.com/rhalbersma/ludi-dctl/tree/main/test/src/perft.
// A tab shows a variant that the library plays, or a table of counts alone.

const ITALIAN_CHANGED = "Italian, one rule changed";
const OTHER_BOARDS = "Other boards";

// A tab has the name that players use, and else the library's name with a capital.
const TITLES = { frysk: "Frysk!", pool: "Pool checkers", spanish: "Spanish, Portuguese" };
const titleOf = (name) => TITLES[name] ?? name[0].toUpperCase() + name.slice(1);

const element = (id) => document.getElementById(`perft-${id}`);
const number = (n) => n.toLocaleString("en-US");

let library, published;
try {
    [library, published] = await Promise.all([
        import("./dref.mjs").then((module) => module.default()),
        fetch(new URL("published.json", import.meta.url)).then((response) => response.json()),
    ]);
} catch (error) {
    element("loading").textContent = "The library did not load: this copy of the site was built without it, or the browser cannot run it.";
    throw error;
}

const { Game, findVariant } = library;

// The goal of a game changes nothing in the counts, so the variants with another goal have no tab.
const variants = library.variants().filter((name) => !name.includes("-"));
const tabOf = (title) => findVariant(title ?? "")?.split("-")[0] ?? variants[0];

let tab;            // the variant, or the title of the table
let game;           // the position shown
let start;          // the position that was set, as a FEN
let lettered;       // whether the squares have letters, as in the notation of the moves
let line = [];      // the moves from there, each with the squares that it goes from and to
let workers = [];

function make(tag, properties = {}, ...children) {
    const e = Object.assign(document.createElement(tag), properties);
    e.append(...children);
    return e;
}

// ---------------------------------------------------------------- the diagram, as on our pages about endgames

function drawBoard() {
    const { width, height } = game;
    const cell = (x, y, fill, more = "") => `<rect x="${x}" y="${y}" width="1" height="1" fill="var(--${fill})"${more}/>`;
    let s = "";
    for (let y = 0; y < height; ++y) {
        for (let x = 0; x < width; ++x) {
            s += cell(x, y, "light");
        }
    }
    const last = line.at(-1)?.ends ?? [];
    for (const { number: square, piece, column: x, row } of game.squares) {
        const y = height - 1 - row;
        s += cell(x, y, "dark");
        if (last.includes(square)) {
            s += cell(x, y, "hl", ' opacity=".55"');
        }
        s += `<text x="${x + 0.06}" y="${y + 0.22}">${lettered ? String.fromCharCode(97 + x) + (row + 1) : square}</text>`;
        const kind = piece.toLowerCase();
        if (kind !== "w" && kind !== "b") {
            continue;
        }
        const cx = x + 0.5, cy = y + 0.5, stroke = `var(--${kind}stroke)`;
        s += `<circle cx="${cx}" cy="${cy + 0.035}" r=".37" fill="rgba(0,0,0,.25)"/>`;
        s += `<circle cx="${cx}" cy="${cy}" r=".37" fill="var(--${kind}piece)" stroke="${stroke}" stroke-width=".03"/>`;
        s += `<circle cx="${cx}" cy="${cy}" r=".25" fill="none" stroke="${stroke}" stroke-width=".02" opacity=".5"/>`;
        if (piece !== kind) {
            s += `<path transform="translate(${cx} ${cy})" d="M-.17 .09 L-.2 -.1 L-.08 -.01 L0 -.15 L.08 -.01 L.2 -.1 L.17 .09 Z" fill="var(--${kind}crown)"/>`;
        }
    }
    element("board").innerHTML = `<svg viewBox="0 0 ${width} ${height}" xmlns="http://www.w3.org/2000/svg" role="img">${s}</svg>`;
    element("board").firstChild.setAttribute("aria-label", game.fen);
}

// ---------------------------------------------------------------- the tables

const everyOrder = () => element("orders").value === "every";

// the moves, each with the number of lines that start with it if they have been counted
function listMoves(counts = []) {
    const rows = game.moves
        .map((move, index) => ({ move, index }))
        .sort((a, b) => a.move.localeCompare(b.move, "en", { numeric: true }))
        .map(({ move, index }) => make("tr", {},
            make("td", {}, make("button", { type: "button", textContent: move, title: "Play this move", onclick: () => play(index, move) })),
            make("td", {}, counts[index] === undefined ? "" : number(counts[index]))));
    element("moves").replaceChildren(...rows);
    element("num-moves").textContent = rows.length === 1 ? "1 legal move" : `${rows.length || "No"} legal moves`;
}

function fenOf(row) {
    const g = new Game(row.variant);
    if (row.fen !== undefined) {
        g.setFen(row.fen);
    }
    const fen = g.fen;
    g.delete();
    return fen;
}

const rowsOf = (title) => published.filter((row) => row.variant === title);
const publishedHere = () => rowsOf(tab).find((row) => row.every === everyOrder() && fenOf(row) === game.fen);

// one row for each depth, and one column for each position and way to count
function publishedTable(title) {
    const rows = rowsOf(title);
    if (rows.length === 0) {
        return [];
    }
    const playable = variants.includes(title);
    const first = Math.min(...rows.map((row) => row.first));
    const last = Math.max(...rows.map((row) => row.first + row.counts.length - 1));
    const position = (row) => !playable ? row.name : make("button", {
        type: "button", textContent: row.name, title: "Set up this position",
        onclick: () => { element("orders").value = row.every ? "every" : "one"; setPosition(row.fen); },
    });
    const source = (row) => row.source === null ? "another program, by mail" : make("a", { href: row.source }, new URL(row.source).hostname.replace("www.", ""));
    const line = (name, cell) => make("tr", {}, make("th", {}, name), ...rows.map((row) => make("th", {}, cell(row))));
    return [
        make("h3", {}, playable ? "Published counts" : title),
        make("div", { className: "scroll" }, make("table", { className: "published" },
            make("thead", {}, line(title === ITALIAN_CHANGED ? "Changed rule" : "Position", position), line("Captures", (row) => row.every ? "every order" : "once")),
            make("tbody", {}, ...Array.from({ length: last - first + 1 }, (_, i) => make("tr", {},
                make("td", {}, first + i),
                ...rows.map((row) => {
                    const count = row.counts[first + i - row.first];
                    const td = make("td", {}, count === undefined ? "" : number(count));
                    td.row = row;
                    td.depth = first + i;
                    return td;
                })))),
            make("tfoot", {}, line("Source", source)))),
    ];
}

// the cell of the published table for the count that was made
const publishedCell = (row, depth) =>
    [...document.querySelectorAll("#perft-published tbody td")].find((td) => td.row === row && td.depth === depth);

// ---------------------------------------------------------------- the position

function refresh() {
    stop();
    element("fen").value = game.fen;
    element("fen").removeAttribute("aria-invalid");
    element("line").textContent = line.map(({ move }) => move).join(" ");
    element("undo").disabled = line.length === 0;
    element("results").replaceChildren();
    element("status").textContent = "";
    const state = { variant: tab, fen: game.fen, depth: element("depth").value, orders: element("orders").value };
    history.replaceState(null, "", `#${new URLSearchParams(state)}`);
    drawBoard();
    listMoves();
}

function play(index, move) {
    line.push({ move, ends: game.ends(index) });
    game.make(index);
    refresh();
}

function setPosition(fen) {
    const next = new Game(tab);
    lettered = /^[a-z]/.test(next.moves[0]);
    if (fen && !next.setFen(fen)) {
        next.delete();
        element("fen").setAttribute("aria-invalid", "true");
        element("status").textContent = "That is not a legal position of this variant.";
        return false;
    }
    game?.delete();
    game = next;
    line = [];
    refresh();
    return true;
}

function show(title, fen) {
    stop();
    tab = title === OTHER_BOARDS ? title : tabOf(title);
    const playable = tab !== OTHER_BOARDS;
    element("tabs").replaceChildren(...[...variants, OTHER_BOARDS].map((name) => {
        const a = make("a", { href: `#${new URLSearchParams({ variant: name })}` }, titleOf(name));
        if (name === tab) {
            a.setAttribute("aria-current", "page");
        }
        return a;
    }));
    element("form").hidden = !playable;
    element("published").replaceChildren(...publishedTable(tab), ...(tab === "italian" ? publishedTable(ITALIAN_CHANGED) : []));
    if (!playable) {
        return;
    }
    const presets = new Map([["Start", undefined], ...rowsOf(tab).map((row) => [row.name, row.fen])]);
    element("presets").replaceChildren(...[...presets].map(([name, preset]) => make("button", { type: "button", textContent: name, onclick: () => setPosition(preset) })));
    if (!setPosition(fen)) {
        const status = element("status").textContent;
        setPosition();
        element("status").textContent = status;
    }
}

// ---------------------------------------------------------------- the counts

function stop() {
    workers.forEach((worker) => worker.terminate());
    workers = [];
    element("run").textContent = "Count";
}

// The counts of all the moves, which the workers take one by one.
function divide(depth) {
    const counts = [];
    const total = game.moves.length;
    return new Promise((resolve, reject) => {
        let next = 0, finished = 0;
        const give = (worker) => {
            if (next < total) {
                worker.postMessage({ variant: tab, fen: game.fen, move: next++, depth, everyOrder: everyOrder() });
            }
        };
        if (total === 0) {
            resolve(counts);
        }
        for (const worker of workers) {
            worker.onmessage = ({ data: { move, count } }) => {
                counts[move] = count;
                listMoves(counts);
                give(worker);
                if (++finished === total) {
                    resolve(counts);
                }
            };
            worker.onerror = reject;
            give(worker);
        }
    });
}

async function run() {
    refresh();
    document.querySelectorAll("#perft-published td").forEach((td) => td.classList.remove("same", "different"));
    const depths = Number(element("depth").value);
    const row = publishedHere();
    const size = Math.max(1, Math.min(navigator.hardwareConcurrency ?? 2, game.moves.length));
    const mine = workers = Array.from({ length: size }, () => new Worker(new URL("worker.mjs", import.meta.url), { type: "module" }));
    element("run").textContent = "Stop";
    for (let depth = 1; depth <= depths; ++depth) {
        element("status").textContent = `Counting to depth ${depth}…`;
        const begin = performance.now();
        let total;
        try {
            total = (await divide(depth)).reduce((sum, n) => sum + n, 0n);
        } catch {
            stop();
            element("status").textContent = `The count to depth ${depth} failed.`;
            return;
        }
        const seconds = (performance.now() - begin) / 1000;
        const known = row?.counts[depth - row.first];
        const verdict = known === undefined ? "" : BigInt(known) === total ? "same" : "different";
        element("results").append(make("tr", {},
            make("td", {}, depth),
            make("td", {}, number(total)),
            make("td", { className: verdict }, { "": "not known", same: "✓ the same", different: `✗ ${known === undefined ? "" : number(known)}` }[verdict]),
            make("td", {}, seconds.toFixed(2)),
            make("td", {}, seconds < 0.05 ? "" : (Number(total) / seconds / 1e6).toFixed(1))));
        if (verdict !== "") {
            publishedCell(row, depth)?.classList.add(verdict);
        }
    }
    if (mine === workers) {
        stop();
        element("status").textContent = `Counted to depth ${depths} with Ludi-dctl ${library.version()}.`;
    }
}

element("fen").onchange = () => setPosition(element("fen").value.trim());
element("orders").onchange = refresh;
element("undo").onclick = () => {
    game.undo();
    line.pop();
    refresh();
};
element("form").onsubmit = (event) => {
    event.preventDefault();
    if (workers.length !== 0) {
        stop();
        element("status").textContent = "Stopped.";
    } else if (element("fen").value === game.fen || setPosition(element("fen").value.trim())) {
        run();
    }
};

function showAddress() {
    const asked = new URLSearchParams(location.hash.slice(1));
    if (Number(asked.get("depth")) > 0) {
        element("depth").value = asked.get("depth");
    }
    if (asked.has("orders")) {
        element("orders").value = asked.get("orders") === "every" ? "every" : "one";
    }
    show(asked.get("variant"), asked.get("fen"));
}

element("loading").remove();
window.addEventListener("hashchange", showAddress);
showAddress();
