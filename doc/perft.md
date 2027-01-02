---
hide:
  - toc
---

# Perft in the browser

Perft counts the ways to play a number of moves in a row from a position. Two programs that know the same rules get the
same count, so it is the usual test of a move generator. Here the library itself runs in your browser, compiled to
WebAssembly from the source of this site, and nothing is sent to a server.

<link rel="stylesheet" href="page.css">
<div id="perft">
  <nav id="perft-tabs" aria-label="Variants"></nav>
  <p id="perft-loading">Loading the library…</p>
  <form id="perft-form" hidden>
    <div>
      <div id="perft-board"></div>
      <div class="row"><button id="perft-undo" type="button">Take back</button> <span id="perft-line"></span></div>
    </div>
    <div>
      <label>FEN <input id="perft-fen" type="text" spellcheck="false" autocomplete="off"></label>
      <div class="row" id="perft-presets"></div>
      <div class="row">
        <label>Depth <input id="perft-depth" type="number" min="1" max="20" value="6"></label>
        <label>Count captures
          <select id="perft-orders">
            <option value="one">once for what they take</option>
            <option value="every">in every order</option>
          </select>
        </label>
        <button id="perft-run" type="submit">Count</button>
      </div>
      <p id="perft-status" role="status"></p>
      <div class="scroll">
        <table class="counts">
          <thead><tr><th>Depth</th><th>Count</th><th>Published</th><th>Seconds</th><th>Million/s</th></tr></thead>
          <tbody id="perft-results"></tbody>
        </table>
      </div>
      <div class="scroll">
        <table class="counts">
          <thead><tr><th id="perft-num-moves">Legal moves</th><th>Lines that start with it</th></tr></thead>
          <tbody id="perft-moves"></tbody>
        </table>
      </div>
    </div>
  </form>
  <div id="perft-published"></div>
</div>
<script type="module" src="page.mjs"></script>

## To find a difference

If your own program has another count, compare the counts of each move, and play the first move that differs by
clicking it. Now count one move less deep, and go on until the two programs list different moves for the same position.
The address of the page holds the position and the depth, so you can send it to someone else.

## What is counted

- Every line of legal moves of exactly that length. A line that a side without moves ends earlier is not counted, and a
  draw by repetition or by a limit on moves ends none.
- A capture of the same pieces to the same square is one move, whatever the order it takes them in. Other programs count
  every order, which gives higher counts from depth 8 or so. The choice above does either, and the tables have both.
- The published counts are those that [Ludi-dctl's tests](https://github.com/rhalbersma/ludi-dctl/tree/main/test/src/perft)
  check, from the source under each column. Those of the Italian rules with one of them changed are Jacopo D'Abundo's.
