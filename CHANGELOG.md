# Changelog

Each release of ludi-dctl (dctl before it joined the ludi family), newest first. A version is a tag `vX.Y.Z` matching
`project(VERSION)` in [CMakeLists.txt](CMakeLists.txt), and an entry is grouped by what a user of the library meets. The
numbers are this repository's pull requests.

## Unreleased

### Added

- `example/hub_to_dxp_bridge.cpp` has an engine that speaks Hub play with another program over the DamExchange protocol.
  As the `follower` it plays the games that the other program asks for, such as KingsRow with its "Make DXP connection",
  and as the `initiator` it asks for them itself.
- `example/dxp_to_hub_bridge.cpp` takes `initiator` for a program that connects to it and asks for the games itself.
  `dxp::guest` and `dxp::guest_session` have that side of the bridge.
- `example/dxp_to_hub_bridge.cpp` tells a program that speaks Hub where the other program is, as in "DamExchange engine at
  localhost:27531", so that two of them have different names in a match.
- `hub::client` has an engine that speaks Hub find the actions, and `hub::prepare` gets one ready. `dxp::engine` takes
  `hub::client`, or anything else with the same functions, in place of the search of this library.
- `example/dxp_to_hub_bridge.cpp` connects over a null modem too, with `dxp_to_hub_bridge serial=DEVICE`, for a program
  that is set to a serial port, real or virtual.
- `example/cb_to_hub_bridge.cpp` takes the name of a game, for an engine that says it plays another one than it does, and
  plays Russian giveaway too.
- `example/cb_to_hub_bridge.cpp` plays with engines that leave the board as it is and only tell their move, with those that
  have no `enginecommand`, and with those that wait for somebody to close a box. The parameter `exact` has an engine that
  overruns its time take exactly its share, or a small one.
- `example/cb_engine.hpp` and `example/dxp_engine.hpp` have all that the two bridges do, for another program that plays with
  the same engines and gets its lines of Hub from elsewhere than the standard input.
- `example/matchreport.cpp`, in place of `example/results.cpp`, has BayesElo make ratings from PDN files in one go, with
  `matchreport games.pdn | bayeselo`, and shows the wins, losses and draws of each player. Of two players it shows the Elo
  difference, normalized Elo and the likelihood of superiority too, with a decimal. It knows that in the files of
  CheckerBoard 1-0 is a win for black.
- `example/dref` is the referee that was ludi-dref: twelve variants with three goals each as one class, `dref::game`, for a
  program that learns only while it runs which variant it plays. The program `dref` answers questions about them in text,
  by the referee protocol of Cute Chess, and a tournament manager starts it as it starts an engine.
- [The site](https://rhalbersma.github.io/ludi-dctl/) has the perft page that was ludi-dref's. It counts the lines of play
  from any position in the browser, beside the published counts, which now have a row for each depth.
- The tests read all files that come with the PDN 3.0 standard, play their games by the rules of their variant, and have
  those with errors refused.

### Changed

- `example/dxp.cpp` and `example/dxp_line.cpp` take `follower` or `initiator`, the words of the DamExchange protocol,
  instead of `follow` or `initiate`.
- `hub::bridge` tells why its engine cannot start on a move: `go` of a session returns a `std::expected` instead of a
  `bool`.
- A program with DamExchange that ends the game itself, as KingsRow does with a draw that it has in its databases, has
  `dxp_to_hub_bridge` say so: `done claim=draw`, or `resign` or `win`. Hub has no word for it, and skips this one.
- `dxp::host` asks for a game of 75 moves when its parameter `moves` is not set, as it did without a limit before. Some
  programs take a game without a limit for one of no moves at all, and end it at once.
- `hub::bridge` ends the game of a program that it leaves, and `dxp::session` has a program end the game that it is
  still in when it does not accept another. A match can then follow one that was broken off.
- `example/cb_to_hub_bridge.cpp` keeps the settings of its engine apart on Windows. Each start is with the defaults of
  the engine, and changes neither those of another copy nor those that the engine has in CheckerBoard.
- `example/cb_to_hub_bridge.cpp` has a stack of 8 MB on Windows, because some engines search too deep for the usual 1 MB.
- `example/cb_to_hub_bridge.cpp` and `example/dxp_to_hub_bridge.cpp` report over Hub what keeps them from starting, such
  as that no program is waiting at the host and the port.
- `example/cb_bridge.cpp` and `example/dxp_bridge.cpp` are now `example/cb_to_hub_bridge.cpp` and
  `example/dxp_to_hub_bridge.cpp`.

## 0.2.0 (2026-12-31)

### Added

- `<ludi/dctl/ui/cb.hpp>` is an engine for [CheckerBoard](https://github.com/eygilbert/CheckerBoard), over version 2 of its
  API: `cb::engine<G>` for each of the 8x8 games in `cb::games`, checkers, suicide, kingscourt, italian, pool, spanish,
  russian, brazilian, czech and thai. `example/cb` makes a library `ludi_<game>.dll` of each.
- `dxp::engine` in `<ludi/dctl/ui/dxp.hpp>` plays matches over the DamExchange protocol, as the initiator with `initiate` or
  as the follower with `follow`. It takes any `dxp::connection`, which sends and receives texts, such as the
  standard input and output in `example/dxp.cpp`, from which `dxp::read_text` reads no more than a message can have. The connection and the messages are in the inline namespaces `dxp::layer1` and
  `dxp::layer2`, after the layers of the protocol.
- `dxp::tcp_socket` and `dxp::null_modem` are each one end of the two protocols of layer 1, without the line itself.
  `example/dxp_line.cpp` has a line for both, a socket or with `serial=DEVICE` a serial port, which it connects to its standard
  input and output, so that `socat EXEC:"dxp follow" EXEC:"dxp_line follow"` has the engine play on it.
- The engines ponder: in the time of the other side they search the position before them, whatever it may play. For
  CheckerBoard, the command `set ponder 0` turns that off, for
  `example/dxp.cpp` the option `ponder=false`, and over Hub the parameter `ponder`. Over Hub they only do so in games on
  the clock, not with a limit on depth or nodes.
- `<ludi/dctl/ui/pdn.hpp>` has whole games, by the [PDN 3.0 standard](https://wiegerw.github.io/pdn/pdf/pdn_standard.pdf).
  `pdn::read_games` reads a file with its tags, comments and variations, and `std::format` writes a game with `{:pdn}`. `pdn::read_line`
  plays the actions of a game by the rules of a variant, and `pdn::to_game` turns them into one. `pdn::read_action` and
  `pdn::write_action` do so for a single action, with the squares in between where a capture is ambiguous.
- `std::format` with `{:bayeselo}` writes the players and the result of a game alone, as PGN for BayesElo to make ratings from, and
  `example/results.cpp` does so for whole files.
- `dxp::engine` hands over every game that is over with `on_game`, and `example/dxp.cpp` saves them with `pdn=FILE`.
- `hub::bridge` has an engine of another protocol play for a program that speaks Hub, such as a tournament manager. `cb::host`
  and `cb::session` are for the engines of CheckerBoard, and `dxp::host` and `dxp::session` for a program at the other end of a
  `dxp::connection`. `example/cb_bridge.cpp` loads the library of such an engine, and `example/dxp_bridge.cpp` connects to
  such a program.
- `search_thread` in `<ludi/dctl/search.hpp>` searches in a thread of its own, so that whoever starts it is free at once: `go` starts
  a search with its `limits`, `ponder_hit` gives one that ponders its limits, and `request_stop` or `stop` ends it. It knows no
  protocol, so that any engine or graphical interface can use it. `search::go` does the same in the thread that calls it, until a
  `std::stop_token` says to stop. The engines for Hub and DamExchange do nothing but wait for the next message, and obey it at once.
- `hub::read_level` reads what a level command says, which `hub::to_limits` makes the limits of a search from, and
  `hub::read_match` the game of a pos command. `cb::write_fen` writes the positions that `cb::read_fen` reads.
- `hub::level` takes an `average`, the time to use for the next action, from a program that divides the time by itself. An engine
  of CheckerBoard then knows only of that time. One that is told to play before it has found an action searches once more.

### Changed

- A name has the prefix `basic_` only where the plain name is a finished type, as `basic_string` is to `string`. What takes a
  variant is a template like `vector`, and has the plain name: `state<V>`, `successor<V>`, `predecessor<V>` and the stages
  `jumps<V>`, `promotions<V>`, `pawn_moves<V>` and `king_moves<V>`, for the same names with `basic_`. So have `action` and
  `mask`, and their headers. `hub::engine_for` is the engine for any list of games, for `hub::basic_engine`. `basic_board` and
  `basic_game` are now in `detail`: `variant_board<V>` and `game<V>` name them.
- The moves of men and kings are walked a block of squares at a time, through ludi-geom's `all_of`: ludi-egdb's database
  builds run 3 to 4% faster under GCC 15, and the same under Clang 22.
- It needs ludi-geom 0.8.0 and ludi-tree 0.3.1, with xstd-bits 0.5.0, xstd-ints 0.6.1 and xstd-misc 0.5.2. CI runs on
  cpp-ci v0.29.0, which leaves out the tests whose inputs are what they were when they last passed.
- **Breaking:** the format specs have whole names. A state takes `{:diagram}` and `{:fen}`, for `d` and `f`, and an action
  `{:algebraic}` and `{:numeric}`, for `a` and `n`. New are `{:hub}` for both, and `{:dxp}` for a state, as those protocols
  write them. `{:hub}` takes the place of `hub::write_action`.
- `pdn::read` throws `std::invalid_argument` for a position with two pieces on a square, or with a pawn where it promotes,
  which it left to an assertion.

- The messages of the DamExchange protocol are plain structs, under its own names for their fields and with its own codes.
  `dxp::read_message` returns nothing for a text that is no message, where the constructors and `dxp::factory` threw, or
  accepted it. `dxp::write_message` takes the place of `str()`, and keeps to the size of each field.

### Fixed

- `rules::czech` writes a capture with an `x`, by articles 8 and 9 of its rulebook, not with a colon.
- `draws::pool` gives three kings 13 moves against one, or 5 when that is on the main diagonal, by rules 27 and 28. The 30
  moves of rule 26 are those of each side, not of both together.
- `draws::frisian` gives two kings seven moves to win against one in, also where they give up a king: the count goes on until the
  last capture, which used to be able to come on the eighth. An `endgame` says so with `is_until_won`.

## 0.1.0 (2026-12-26)

The first release. What it changes from dctl as it stood before December 2026:

### Renamed

- dctl is ludi-dctl, one library of the ludi family beside ludi-geom and ludi-tree. Its headers are `<ludi/dctl/...>`,
  its namespace is `ludi::dctl`, its target is `ludi::dctl`, and its options are spelled `LUDI_DCTL_...` (#59).

### Libraries underneath

- CMake 4.2 is the oldest version that builds it.
- It needs xstd-ints 0.6.0, xstd-misc 0.5.1, xstd-bits 0.4.0, ludi-geom 0.7.0 and ludi-tree 0.3.0.
- Boards, directions, bit boards and rays come from ludi-geom (#59, #62).
- Perft and the search come from ludi-tree, whose search `<ludi/dctl/search.hpp>` reports on in draughts notation (#64).
- The endgame database code is out of the build, shelved in `old/` until ludi-egdb takes its place (#59).

### Variants and rules

- A `variant` is a whole game: `rules`, `board`, `setup`, `goals` and `draws`. The rules and the board make its states
  and actions, and variants that share those share `basic_state` and `basic_successor` too. A `|` puts one together from
  its parts, or changes a part, `rules::russian | boards::russian | draws::russian`. Goals add up, and a `-` takes them
  away: `variants::checkers | goals::misere`. `frysk`, `giveaway`, `breakthrough`, `suicide` and `kingscourt` are new.
- What a rulebook answers with yes or no is a `rule`, a set of flags in `rules_def::flags`, in place of ten `bool` members and
  a list of criteria. A `|` adds one and a `-` takes one away, `rules::international | rule::halt_behind_king` being those
  of Killer.
- The rules of the rulebooks are in the namespace `rules`, of the type `rules_def`, which used to be `rules` itself.
- `setup` is new: who starts, and how many rows are empty. Both used to be in `rules`. As the type of a state no longer
  tells where a game starts, `initial_state<V>()` does, and `basic_state<V>::initial` takes a setup.
- A `board` no longer says how it is padded for the move generator: that follows from the rules, so that Frisian draughts
  can be put on any board, as in `rules::frisian | boards::micro`. The board of a variant is `variant_board<V>`.
- The criteria by which one capture takes precedence over another are flags too, which decide in a fixed order (#61).
- Italian ordering precedence prefers the capture that takes a king soonest, as Art. 6.9 has it (#60). An action keeps
  the order of its captured kings as an array of `bool`, whose lexicographic order that is.
- Black starts a game of checkers and of pool checkers, as their rules have it; White used to. The first side is
  `first_to_move` in `setup`.
- A Frisian state tracks the consecutive moves of the same king, which the rules limit to three (#64).

### Moves and states

- Up to 128 actions are held in place, and generating them is `noexcept` (#63).
- The actions can be generated in stages, by kind of piece and kind of move, and `all_of` stops as soon as one
  fails (#64).
- `diagram<Token>(position)` lays the pieces over one another as `ludi::geom` layers. It takes the place of `content` and
  of a `diagram` that called a function for each square.
- `pdn::read` takes ranges of squares, as PDN 3.0 does: `W:W31-50:B1-20`. It used to read only the ends of each.
  It takes squares by letter and number as well, `W:Wa1,c3`, and throws on what is not a FEN, which it used to skip.
- `std::format` prints a state as its diagram, `{:d}`, or its FEN, `{:f}`, and an action in the notation of its rules,
  `{}`, or in algebraic, `{:a}`, or numeric notation, `{:n}`. The library no longer uses iostreams: `operator<<`, the
  manipulators `diag`, `fen`, `algebraic`, `numeric`, `setpushsep` and `setjumpsep`, and `str_numeric` and
  `str_algebraic` are gone.
- `<ludi/dctl/ui/hub.hpp>` is new: an engine for version 2 of the Hub protocol, over any channel that gives it lines,
  and `example/hub.cpp` for one over the standard input and output. `hub::basic_engine` plays any list of games, each a
  name and a variant.
- `goals`, a set of flags, takes the place of `objective`, and `goals::breakthrough` is new: the first king wins. The game
  and the search share the one definition of where play ends and who has won. The search used to know the giveaway only
  at the end of play, and now also has it evaluate a state: fewer pieces are better.
- `draws` is new: repetition, moves without progress, a lone king each, and limits on endgames against a lone king, more
  than one of which can count at a time. The numbers have moved there from `rules`. Those of the rulebooks are in
  the namespace of that name, such as `draws::international`, of the type `draws_def`. Those of Czech, Russian, Brazilian
  and Portuguese/Spanish draughts are new, and breakthrough has none, as it cannot be drawn. `draws | repetitions{3}` sets
  the number of repetitions, and `draws - endgames` leaves out the limits against a lone king.
- `record` is new: the states of a game so far, which tell whether it is drawn. `search::deepen` takes one instead of a
  state to search with an eye to draws, as the Hub engine does.
- The evaluation reads its weights within bounds on boards of more than ten rows.
- `search::deepen` hands over what it finds at each depth, and can be stopped. `analyze` is built on it.
- `search::remember_line` puts a line into the hash table, for the next search to try first.
- States and actions have Boost.Hash2 hooks. The search looks its table up by a state's hash, and tells repetition by
  it (#64).
- In C++26, GCC no longer writes over the unused storage of a list of actions.
- Perft counts are 64 bits wide on every target.

### Project

- CI runs on workflows rendered from rhalbersma/cpp-ci (#58), among them 32-bit x86 builds and builds against hardened
  standard libraries. It runs the perft suites, and weekly the search suites, lints both, and holds coverage to a
  minimum.
