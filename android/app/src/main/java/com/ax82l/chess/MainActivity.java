// MainActivity.java
/*

* Chess — Terminal Chess Platform
* Copyright (C) 2026 ax82l
* 
* This program is free software: you can redistribute it and/or modify
* it under the terms of the GNU General Public License as published by
* the Free Software Foundation, either version 3 of the License, or
* (at your option) any later version.
* 
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
* 
* You should have received a copy of the GNU General Public License
* along with this program. If not, see <https://www.gnu.org/licenses/>.
  */
package com.ax82l.chess;
import android.app.*;
import android.content.*;
import android.graphics.Typeface;
import android.os.*;
import android.text.*;
import android.text.style.ForegroundColorSpan;
import android.view.*;
import android.widget.*;
import java.util.*;
import java.util.concurrent.*;

// Screens follow terminal/src: same names, same order, same placement.
public class MainActivity extends Activity {
    private static final int DEFAULT = 0, PVE = 1, WHITE = 2, BLACK = 3, ANALYSIS = 4;
    private static final String[] SLOT = {"default", "pve", "white", "black", "analysis"};
    private static final String[] SLOT_LABEL = {"Default engine", "PvE opponent", "White engine", "Black engine", "Analysis engine"};
    private static final int PLAY = 0, HINT = 1, EVAL = 2;
    private static final String START = "RNBQKBNRPPPPPPPP................................pppppppprnbqkbnr";
    private static final String HELP = "Moves: tap a piece then a square, or type e2e4 / Nf3.\n\n"
            + "/n  new game\n/undo  /redo\n/r  resign\n/d  offer a draw\n/flip\n/fen  /ifen <fen>\n/e  editor\n"
            + "/san  /isan <moves>\n/s  engine settings\n/a  /eval  evaluate\n/hint\n/sendraw <uci>\n"
            + "/theme\n/gm  game rules\n/debug\n/help\n/exit";

    private final Handler handler = new Handler(Looper.getMainLooper());
    private final ExecutorService loader = Executors.newSingleThreadExecutor();
    private final Engine[] engines = new Engine[5];
    private final String[] engineSpecs = new String[5];
    private final boolean[] loading = new boolean[5], failed = new boolean[5];

    private SharedPreferences prefs;
    private BoardView board;
    private LinearLayout body, actions;
    private TextView status, info, dev, noticeView, clockTop, clockBottom;
    private String notice = "", screen = "main", stateKey = "", infoText = "";
    private String mode, gameMode;
    private boolean humanWhite, gameHumanWhite, autoFlip, devOn, resumed, castlingPanel;

    private int selected = -1, promoteFrom = -1, promoteTo = -1;
    private String confirm;            // question waiting for Yes / No
    private Runnable confirmed;

    private final char[] edit = new char[64];
    private final boolean[] castle = new boolean[4];
    private String editSide = "w";
    private char armed = 0;
    private int picked = -1;

    private Engine searching;
    private boolean thinking;
    private int searchToken;
    private int hintFrom = -1, hintTo = -1;
    private long hintRevision;

    private int pick = DEFAULT;        // slot the engine screens are working on
    private boolean picking;           // opened to fill that slot, not from the main menu
    private String viewSpec;
    private Engine probe;

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        prefs = getPreferences(MODE_PRIVATE);
        mode = prefs.getString("mode", "PvP");
        gameMode = prefs.getString("gameMode", "PvP");
        humanWhite = prefs.getBoolean("humanWhite", true);
        gameHumanWhite = prefs.getBoolean("gameHumanWhite", true);
        autoFlip = prefs.getBoolean("autoFlip", false);
        board = new BoardView(this);
        board.theme = prefs.getInt("theme", 0);
        board.flip = prefs.getBoolean("flip", false);
        applyRules();
        String game = prefs.getString("game", null);
        if (game == null) Core.start(0, 0, ""); else Core.load(game);
        final java.io.File dir = getFilesDir();
        loader.execute(() -> {
            try (java.io.InputStream in = getAssets().open("seed_puzzles.txt")) {
                java.io.File seed = new java.io.File(dir, "seed.txt");
                java.nio.file.Files.copy(in, seed.toPath(), java.nio.file.StandardCopyOption.REPLACE_EXISTING);
                Core.openPuzzles(dir.getPath(), seed.getPath());
                handler.post(() -> { if (resumed && prefs.getBoolean("generate", false)) Core.generate(true); });
            } catch (java.io.IOException e) { handler.post(() -> note("Could not load puzzles")); }
        });
        show("main");
    }

    // ---------- small helpers ----------
    private boolean on(String key) { return prefs.getBoolean(key, !key.equals("all")); }
    private void flip(String key) { prefs.edit().putBoolean(key, !on(key)).apply(); }
    private static String state(boolean v) { return v ? "ON" : "OFF"; }
    private void applyRules() { Core.rules(on("three"), on("fifty")); }

    private TextView label(String s, int size) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(0xFFDDDDDD);
        t.setTypeface(Typeface.MONOSPACE);
        t.setPadding(24, 8, 24, 8);
        t.setTextDirection(View.TEXT_DIRECTION_LTR);
        return t;
    }
    private TextView text(String s, int size) {
        TextView t = label(s, size);
        body.addView(t);
        return t;
    }
    private void item(String name, Runnable action) {
        SpannableString s = new SpannableString("  " + name);
        if (name.endsWith(": ON")) s.setSpan(new ForegroundColorSpan(0xFF66FF66), s.length() - 2, s.length(), 0);
        if (name.endsWith(": OFF")) s.setSpan(new ForegroundColorSpan(0xFFFF5555), s.length() - 3, s.length(), 0);
        TextView t = text("", 18);
        t.setText(s);
        t.setPadding(24, 24, 24, 24);
        t.setOnClickListener(v -> action.run());
    }
    private void row(String[] names, java.util.function.IntConsumer action) {
        LinearLayout line = new LinearLayout(this);
        for (int i = 0; i < names.length; i++) {
            Button b = new Button(this);
            b.setText(names[i]);
            b.setAllCaps(false);
            b.setTypeface(Typeface.MONOSPACE);
            b.setMinWidth(0);
            b.setMinimumWidth(0);
            b.setPadding(4, 4, 4, 4);
            final int index = i;
            b.setOnClickListener(v -> action.accept(index));
            line.addView(b, new LinearLayout.LayoutParams(0, -2, 1));
        }
        body.addView(line);
    }
    private void ask(String title, String initial, java.util.function.Consumer<String> done) {
        EditText in = new EditText(this);
        in.setText(initial);
        new AlertDialog.Builder(this).setTitle(title).setView(in)
            .setPositiveButton("OK", (d, w) -> done.accept(in.getText().toString().trim())).show();
    }
    private void message(String title, String s) { new AlertDialog.Builder(this).setTitle(title).setMessage(s).show(); }
    private void confirmRow() {
        if (confirm == null) return;
        text(confirm, 16);
        row(new String[]{"Yes", "No"}, i -> {
            Runnable yes = confirmed;
            confirm = null;
            confirmed = null;
            if (i == 0) yes.run();
            refresh();
        });
    }
    private void confirm(String question, Runnable yes) { confirm = question; confirmed = yes; refresh(); }

    // ---------- navigation ----------
    private void refresh() { show(screen); }
    private void show(String name) {
        boolean moved = !name.equals(screen);
        if (moved) {
            cancelSearch();
            confirm = null;
            castlingPanel = false;
            selected = promoteFrom = promoteTo = hintFrom = -1;
            hintTo = -1;
            infoText = "";
            if (screen.equals("Game")) Core.pause();
            if (screen.equals("Engine") ) closeProbe();
        }
        screen = name;
        Core.useReview(name.equals("Analysis") || name.equals("Analysis setup"));
        if (!name.equals("Puzzles")) Core.leavePuzzles();
        if (name.equals("Game") && resumed) Core.resume();
        applyTheme();

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(0xFF101010);
        root.setFitsSystemWindows(true);
        LinearLayout bar = new LinearLayout(this);
        TextView title = label("Chess by ax82l  |  " + title(name), 16);
        title.setTextColor(0xFF66FF66);
        title.setPadding(24, 24, 24, 24);
        bar.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
        Button dots = new Button(this);
        dots.setText("\u22EE");
        dots.setOnClickListener(v -> sideMenu());
        bar.addView(dots);
        root.addView(bar);
        ScrollView scroll = new ScrollView(this);
        body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(body);
        root.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        dev = label("", 11);
        dev.setTextColor(0xFF66FF66);
        if (devOn) root.addView(dev);
        noticeView = label("", 15);
        noticeView.setTextColor(0xFFFFD75F);
        noticeView.setPadding(24, 16, 24, 16);
        root.addView(noticeView);
        drawNotice();

        status = info = clockTop = clockBottom = null;
        actions = null;
        stateKey = "";
        if (board.getParent() != null) ((ViewGroup) board.getParent()).removeView(board);
        board.onSquare = null;
        switch (name) {
            case "main": mainMenu(); break;
            case "New Game": newGame(); break;
            case "Game rules": rules(); break;
            case "Time control": timeControl(); break;
            case "Engine Settings": engineList(); break;
            case "Engine": enginePage(); break;
            case "Game": case "Puzzles": case "Analysis": boardScreen(); break;
            case "Theme": themeScreen(); break;
            case "Puzzle menu": puzzleMenu(); break;
            case "Analysis setup": analysisSetup(); break;
            case "Edit board": editor(); break;
        }
        setContentView(root);
    }
    private static String title(String name) {
        switch (name) {
            case "main": return "Main Menu";
            case "Game": return "In Game";
            case "Edit board": return "Editor";
            default: return name;
        }
    }
    private void mainMenu() {
        item("Continue game", () -> show("Game"));
        item("New Game", () -> show("New Game"));
        item("Analysis", () -> show("Analysis setup"));
        item("Puzzles", () -> show("Puzzle menu"));
        item("Theme", () -> show("Theme"));
        item("Engine Settings", () -> { pick = DEFAULT; picking = false; show("Engine Settings"); });
        item("Help", () -> message("Help", HELP));
        item("About", () -> message("About", Core.about()
                + "\nIncludes Stockfish 19 (GPL-3.0).\nSource: github.com/official-stockfish/Stockfish, tag sf_19\n\n" + license()));
        item("Exit", this::finish);
    }

    // ---------- new game ----------
    private String license() {
        try (java.util.Scanner in = new java.util.Scanner(getAssets().open("LICENSE.txt"), "UTF-8")) {
            return in.useDelimiter("\\A").next();
        } catch (java.io.IOException e) { return "GNU General Public License v3"; }
    }
    private void newGame() {
        String[] modes = {"PvP", "PvE", "EvE"};
        String[] names = new String[3];
        for (int i = 0; i < 3; i++) names[i] = modes[i].equals(mode) ? "[ " + modes[i] + " ]" : modes[i];
        row(names, i -> { mode = modes[i]; refresh(); });
        item("Play", this::play);
        item("Game rules", () -> show("Game rules"));
        item("Time control: " + (prefs.getBoolean("timed", false) ? prefs.getInt("min", 10) + "+" + prefs.getInt("inc", 0) : "Unlimited"), () -> show("Time control"));
        if (mode.equals("PvP")) item("Flip board: " + state(autoFlip), () -> { autoFlip = !autoFlip; refresh(); });
        else if (mode.equals("PvE")) item("Engine: " + engineName(spec(PVE)), () -> chooseEngine(PVE));
        else {
            item("White: " + engineName(spec(WHITE)), () -> chooseEngine(WHITE));
            item("Black: " + engineName(spec(BLACK)), () -> chooseEngine(BLACK));
        }
        item("Edit board", this::openEditor);
        if (mode.equals("PvE")) item("Play as: " + (humanWhite ? "White" : "Black"), () -> { humanWhite = !humanWhite; refresh(); });
        item("Exit", () -> show("main"));
    }
    private void play() {
        if (mode.equals("PvE") && spec(PVE).isEmpty() || mode.equals("EvE") && (spec(WHITE).isEmpty() || spec(BLACK).isEmpty())) {
            note("Choose an engine first");
            return;
        }
        gameMode = mode;
        gameHumanWhite = humanWhite;
        startGame();
    }
    private void startGame() {
        cancelSearch();
        Arrays.fill(failed, false);
        Core.useReview(false);
        Core.blackTime(prefs.getBoolean("same", true) ? -1 : prefs.getInt("bmin", 10), prefs.getInt("binc", 0));
        boolean timed = prefs.getBoolean("timed", false);
        Core.start(timed ? prefs.getInt("min", 10) : 0, timed ? prefs.getInt("inc", 0) : 0, prefs.getString("custom", ""));
        for (Engine e : engines) if (e != null) e.newGame();
        board.flip = gameMode.equals("PvE") && !gameHumanWhite;
        selected = promoteFrom = hintFrom = hintTo = -1;
        show("Game");
    }
    private void rules() {
        String[][] rows = {{"legal", "Show legal moves"}, {"all", "Show all legal moves"}, {"fifty", "Fifty-move rule"},
                {"three", "Threefold repetition"}, {"hints", "Hints"}, {"undo", "Undo/Redo"}};
        for (String[] r : rows) item(r[1] + ": " + state(on(r[0])), () -> { flip(r[0]); applyRules(); refresh(); });
        item("Save rules", () -> {
            SharedPreferences.Editor e = prefs.edit();
            for (String[] r : rows) e.putBoolean("saved_" + r[0], on(r[0]));
            e.putBoolean("rulesSaved", true).apply();
            note("Game rules saved.");
        });
        item("Load rules", () -> {
            if (!prefs.getBoolean("rulesSaved", false)) { note("No saved game rules found."); return; }
            SharedPreferences.Editor e = prefs.edit();
            for (String[] r : rows) e.putBoolean(r[0], prefs.getBoolean("saved_" + r[0], on(r[0])));
            e.apply();
            applyRules();
            refresh();
            note("Game rules loaded.");
        });
        item("Exit", () -> show("New Game"));
    }
    private void timeControl() {
        boolean timed = prefs.getBoolean("timed", false);
        item("Clock: " + (timed ? "Timed" : "Unlimited"), () -> { prefs.edit().putBoolean("timed", !timed).apply(); refresh(); });
        if (timed) {
            boolean same = prefs.getBoolean("same", true);
            item("Time for: " + (same ? "Both sides the same" : "White and Black separately"), () -> { prefs.edit().putBoolean("same", !same).apply(); refresh(); });
            item(same ? "Preset…" : "White preset…", () -> preset("min", "inc"));
            number(same ? "Minutes" : "White Minutes", "min", 10, 1, 100000);
            number(same ? "Increment (s)" : "White Increment (s)", "inc", 0, 0, 100000);
            if (!same) {
                item("Black preset…", () -> preset("bmin", "binc"));
                number("Black Minutes", "bmin", 10, 1, 100000);
                number("Black Increment (s)", "binc", 0, 0, 100000);
            }
        }
        item("Exit", () -> show("New Game"));
    }
    private void preset(String minutes, String increment) {
        String[] rows = Core.presets().split("\n");
        new AlertDialog.Builder(this).setItems(rows, (d, i) -> {
            String[] t = rows[i].substring(rows[i].lastIndexOf(' ') + 1).split("\\+");
            prefs.edit().putInt(minutes, Integer.parseInt(t[0])).putInt(increment, Integer.parseInt(t[1])).apply();
            refresh();
        }).show();
    }
    private void number(String name, String key, int fallback, int low, int high) {
        item(name + ": " + prefs.getInt(key, fallback), () -> askNumber(name, low, high, v -> {
            prefs.edit().putInt(key, v).apply();
            refresh();
        }));
    }
    private void askNumber(String name, int low, int high, java.util.function.IntConsumer done) {
        EditText in = new EditText(this);
        in.setInputType(InputType.TYPE_CLASS_NUMBER | (low < 0 ? InputType.TYPE_NUMBER_FLAG_SIGNED : 0));
        new AlertDialog.Builder(this).setTitle(name).setView(in).setPositiveButton("OK", (d, w) -> {
            try { done.accept((int) Math.max(low, Math.min(high, Long.parseLong(in.getText().toString())))); }
            catch (NumberFormatException e) { note("Invalid number"); }
        }).show();
    }

    // ---------- game, analysis, puzzles ----------
    private void boardScreen() {
        board.onSquare = this::tap;
        if (screen.equals("Game")) clockTop = text("", 18);
        body.addView(board);
        if (screen.equals("Game")) clockBottom = text("", 18);
        status = text("", 16);
        actions = new LinearLayout(this);
        actions.setOrientation(LinearLayout.VERTICAL);
        body.addView(actions);
        info = text(infoText, 13);
        update();
    }
    private boolean engineToMove() {
        return screen.equals("Game") && (gameMode.equals("EvE") || gameMode.equals("PvE") && Core.whiteToMove() != gameHumanWhite);
    }
    private void tap(int sq) {
        if (engineToMove()) { note(gameMode.equals("EvE") ? "EvE: the board is locked." : "The engine is thinking - wait for its move."); return; }
        int[] moves = Core.moves();
        if (selected >= 0) {
            for (int i = 0; i < moves.length; i += 3) {
                if (moves[i] != selected || moves[i + 1] != sq) continue;
                if (moves[i + 2] != 0) { promoteFrom = selected; promoteTo = sq; }
                else userMove(selected, sq, 0);
                selected = -1;
                fillActions();
                redraw();
                return;
            }
        }
        selected = Core.pieces().charAt(sq) == '.' ? -1 : sq;
        promoteFrom = -1;
        fillActions();
        redraw();
    }
    private void userMove(int from, int to, int promotion) {
        cancelSearch();   // a hint or evaluation of the old position
        Core.move(from, to, promotion);
    }
    private void redraw() {
        if (status == null) return;
        if (screen.equals("Puzzles")) board.flip = Core.flipped();
        else if (screen.equals("Game") && gameMode.equals("PvP") && autoFlip) board.flip = !Core.whiteToMove();
        board.pieces = Core.pieces();
        int[] m = Core.marks();
        board.lastFrom = m[0];
        board.lastTo = m[1];
        board.check = m[2];
        if (hintFrom >= 0 && hintRevision != Core.revision()) hintFrom = hintTo = -1;
        board.hintFrom = screen.equals("Puzzles") ? m[3] : hintFrom;
        board.hintTo = screen.equals("Puzzles") ? m[4] : hintTo;
        board.selected = selected;
        Arrays.fill(board.dots, false);
        if (selected >= 0 ? on("legal") : on("all")) {
            int[] moves = Core.moves();
            for (int i = 0; i < moves.length; i += 3)
                if (selected < 0 || moves[i] == selected) board.dots[moves[i + 1]] = true;
        }
        board.invalidate();
    }
    private void fillActions() {
        if (actions == null) return;
        LinearLayout outer = body;
        body = actions;
        actions.removeAllViews();
        if (promoteFrom >= 0) {
            text("Promote to:", 16);
            // values follow PieceType: queen 5, rook 4, bishop 3, knight 2
            row(new String[]{"Queen", "Rook", "Bishop", "Knight", "Cancel"}, i -> {
                if (i < 4) userMove(promoteFrom, promoteTo, 5 - i);
                promoteFrom = -1;
                fillActions();
                redraw();
            });
        }
        confirmRow();
        if (screen.equals("Puzzles")) puzzleActions();
        else if (screen.equals("Analysis")) analysisActions();
        else gameActions();
        body = outer;
    }
    private void gameActions() {
        boolean over = !Core.result().equals("*");
        boolean eve = gameMode.equals("EvE"), pve = gameMode.equals("PvE");
        if (!eve && on("undo") && Core.canUndo()) item("Undo", () -> {
            cancelSearch();
            if (pve) Core.undoFor(gameHumanWhite); else Core.undo();
            selected = promoteFrom = -1;
            update();
        });
        if (!eve && on("undo") && Core.canRedo()) item("Redo", () -> {
            cancelSearch();
            if (pve) Core.redoFor(gameHumanWhite); else Core.redo();
            selected = promoteFrom = -1;
            update();
        });
        if (!over) {
            if (!eve && on("hints")) item("Hint", this::hint);
            if (!gameMode.equals("PvP")) item("Stop", () -> {
                if (searching != null) searching.stopNow(); else note("No engine is thinking right now.");
            });
            if (!eve) item("Resign", () -> confirm("Resign the game?", () -> {
                cancelSearch();
                Core.resign(pve ? gameHumanWhite : Core.whiteToMove());
            }));
            if (gameMode.equals("PvP")) item("Draw", () -> confirm("Offer a draw?", Core::draw));
        }
        item("New game", this::startGame);
        if (over || eve) item("Exit", () -> show("main"));
    }
    private void analysisActions() {
        if (Core.canUndo()) item("Back", () -> { cancelSearch(); Core.undo(); infoText = ""; selected = -1; update(); });
        if (Core.canRedo()) item("Forward", () -> { cancelSearch(); Core.redo(); infoText = ""; selected = -1; update(); });
        item("Evaluate", this::evaluate);
        item("Choose engine", () -> chooseEngine(ANALYSIS));
        item("Load FEN", () -> ask("FEN", "", v -> run("/ifen " + v)));
        item("Load SAN", () -> ask("Moves (SAN, e.g. e4 e5 Nf3)", "", this::loadSan));
        item("Exit", () -> show("main"));
    }
    private void puzzleActions() {
        int s = Core.puzzleState();
        boolean finished = (s & 1) != 0, locked = (s & 2) != 0;
        if (finished) item("Next puzzle", this::nextPuzzle);
        else {
            if (!locked) item("Hint", () -> { Core.hint(); update(); });
            item("Solution", () -> { Core.reveal(); update(); });
            item(locked ? "Next puzzle" : "Skip", this::nextPuzzle);
        }
        item("Exit", () -> show("main"));
    }
    private void nextPuzzle() {
        if (!Core.puzzlesReady()) { note("Loading puzzles..."); return; }
        selected = promoteFrom = -1;
        if (Core.nextPuzzle()) show("Puzzles"); else note("No puzzle found");
    }
    // redraws only when something changed
    private void update() {
        if (status == null) return;
        String s = Core.status();
        if (clockTop != null) {
            boolean topWhite = board.flip;
            String top = Core.clockOf(topWhite), bottom = Core.clockOf(!topWhite);
            clockTop.setText(top.isEmpty() ? "" : (topWhite ? "White  " : "Black  ") + top);
            clockBottom.setText(bottom.isEmpty() ? "" : (topWhite ? "Black  " : "White  ") + bottom);
            clockTop.setVisibility(top.isEmpty() ? View.GONE : View.VISIBLE);
            clockBottom.setVisibility(bottom.isEmpty() ? View.GONE : View.VISIBLE);
        }
        String key = Core.revision() + "|" + s + "|" + (screen.equals("Puzzles") ? Core.puzzleState() : 0);
        if (key.equals(stateKey)) return;
        stateKey = key;
        status.setText(screen.equals("Puzzles") ? s : s.equals("*") ? (Core.whiteToMove() ? "White to move" : "Black to move") : s);
        fillActions();
        redraw();
    }

    // ---------- engines ----------
    private Map<String, String> installed() {
        Map<String, String> found = new LinkedHashMap<>();
        java.io.File sf = new java.io.File(getApplicationInfo().nativeLibraryDir, "libstockfish.so");
        java.io.File fast = new java.io.File(sf.getParentFile(), "libstockfish_dotprod.so");
        if (sf.exists()) found.put("sf", (hasDotProd() && fast.exists() ? fast : sf).getPath());
        for (Map.Entry<String, String> e : Oex.find(this).entrySet()) found.put("oex:" + e.getKey(), e.getValue());
        return found;
    }
    private static boolean hasDotProd() {
        try (java.util.Scanner in = new java.util.Scanner(new java.io.File("/proc/cpuinfo"))) {
            while (in.hasNextLine()) if (in.nextLine().contains("asimddp")) return true;
        } catch (java.io.IOException ignored) { }
        return false;
    }
    private static String engineName(String spec) {
        if (spec.isEmpty()) return "none";
        if (spec.equals("sf")) return "Stockfish 19";
        return spec.startsWith("oex:") ? spec.substring(4) : spec;
    }
    private String spec(int slot) {
        String own = prefs.getString("engine_" + SLOT[slot], "");
        if (!own.isEmpty()) return own;
        String fallback = prefs.getString("engine_default", "");
        if (!fallback.isEmpty()) return fallback;
        return new java.io.File(getApplicationInfo().nativeLibraryDir, "libstockfish.so").exists() ? "sf" : "";
    }
    private Engine launch(String spec) throws Exception {
        if (spec.startsWith("root:")) return Engine.root(spec.substring(5));
        String path = installed().get(spec);
        if (path == null) throw new java.io.IOException("the chosen engine is no longer available");
        return new Engine(path);
    }
    private void applyOptions(Engine engine, String spec) {
        for (Engine.Option o : engine.options) {
            String value = prefs.getString("opt|" + spec + "|" + o.name, null);
            if (value != null && !o.type.equals("button")) engine.option(o.name, value);
        }
    }
    private void withEngine(int slot, java.util.function.Consumer<Engine> ready, Runnable failure) {
        String spec = spec(slot);
        if (spec.isEmpty()) { failed[slot] = true; note("Choose an engine first"); failure.run(); return; }
        Engine current = engines[slot];
        if (current != null && current.alive() && spec.equals(engineSpecs[slot])) { ready.accept(current); return; }
        if (loading[slot]) { failure.run(); return; }
        if (current != null) current.close();
        engines[slot] = null;
        loading[slot] = true;
        loader.execute(() -> {
            try {
                Engine loaded = launch(spec);
                handler.post(() -> {
                    loading[slot] = false;
                    if (isDestroyed()) { loaded.close(); return; }
                    engines[slot] = loaded;
                    engineSpecs[slot] = spec;
                    applyOptions(loaded, spec);
                    ready.accept(loaded);
                });
            } catch (Exception e) {
                handler.post(() -> {
                    loading[slot] = false;
                    failed[slot] = true;
                    note("Engine failed: " + e.getMessage());
                    failure.run();
                });
            }
        });
    }
    private void cancelSearch() {
        searchToken++;
        if (searching != null) searching.cancel();
        searching = null;
        if (thinking && screen.equals("Game") && resumed) Core.resume();   // a hint had paused the clock
        thinking = false;
    }
    private void think(int slot, int kind) {
        if (thinking) return;
        thinking = true;
        final int token = ++searchToken;
        final long revision = Core.revision();
        final boolean white = Core.whiteToMove();
        if (kind == HINT) Core.pause();
        withEngine(slot, engine -> {
            if (token != searchToken || revision != Core.revision() || isFinishing()) return;
            int depth = prefs.getInt("depth_" + SLOT[slot], 0);
            long millis = prefs.getInt("time_" + SLOT[slot], 1) * 1000L;
            String clock = kind == PLAY ? Core.clockArgs() : "";
            if (kind != PLAY && depth == 0 && millis == 0) millis = 5000;
            String go = clock + (depth > 0 ? " depth " + depth : "") + (millis > 0 ? " movetime " + millis : "");
            if (go.isEmpty()) go = " infinite";
            // no time limit means no watchdog; with a clock the flag ends the game first
            long timeout = millis > 0 ? millis + 15000 : 0;
            searching = engine;
            engine.search(Core.enginePosition(), go, timeout,
                    (reply, error) -> handler.post(() -> answer(token, revision, slot, kind, white, reply, error)));
        }, () -> {
            if (token != searchToken) return;
            thinking = false;
            if (kind == HINT) Core.resume();
        });
    }
    private void answer(int token, long revision, int slot, int kind, boolean white, Engine.Reply reply, Exception error) {
        if (token != searchToken || isDestroyed()) return;
        thinking = false;
        searching = null;
        if (kind == HINT) Core.resume();
        if (revision != Core.revision()) return;
        if (error != null) {
            if (engines[slot] != null) engines[slot].close();
            engines[slot] = null;
            failed[slot] = true;
            if (kind == PLAY) Core.resign(white);
            note(kind == PLAY ? "Engine disconnected - game ended." : "The engine disconnected.");
            update();
            return;
        }
        String best = reply.best;
        int from = -1, to = -1, promotion = 0;
        if (best.matches("[a-h][1-8][a-h][1-8][nbrq]?")) {
            from = square(best, 0);
            to = square(best, 2);
            if (best.length() > 4) promotion = "  nbrq".indexOf(best.charAt(4));
        }
        if (kind == PLAY) {
            if (on("info_" + SLOT[slot])) infoText = "ENGINE INFO  " + (white ? "White" : "Black") + "\n" + describe(reply);
            if (from < 0 || !Core.move(from, to, promotion)) {
                if (Core.result().equals("*")) {
                    Core.resign(white);
                    note("Engine returned an unplayable move (" + best + ") - game ended.");
                }
            }
            selected = -1;
        } else {
            infoText = describe(reply);
            if (from >= 0) {
                hintFrom = from;
                hintTo = to;
                hintRevision = revision;
                note((kind == HINT ? "Hint: " : "Best move: ") + best);
                final int shownToken = searchToken;
                if (kind == HINT) handler.postDelayed(() -> {
                    if (shownToken == searchToken) { hintFrom = hintTo = -1; redraw(); }
                }, 10000);
            }
        }
        if (info != null) info.setText(infoText);
        stateKey = "";
        update();
    }
    private void hint() {
        if (engineToMove() || !Core.result().equals("*")) { note("Hints are only available on your own turn."); return; }
        if (thinking) { note("The engine is already thinking."); return; }
        note("Thinking of a hint...");
        think(gameMode.equals("PvE") ? PVE : DEFAULT, HINT);
    }
    private void evaluate() {
        if (thinking) { note("The engine is already thinking."); return; }
        if (!Core.result().equals("*")) { note("The game is over in this position."); return; }
        failed[ANALYSIS] = false;
        note("Evaluating...");
        think(ANALYSIS, EVAL);
    }
    private static String describe(Engine.Reply r) {
        String[] t = r.info.split(" ");
        StringBuilder out = new StringBuilder();
        String[][] keys = {{"depth", "Depth"}, {"seldepth", "SelDepth"}, {"time", "Time (ms)"}, {"nodes", "Nodes"}, {"nps", "NPS"}, {"hashfull", "Hash"}, {"tbhits", "TB hits"}};
        for (String[] k : keys)
            for (int i = 0; i + 1 < t.length; i++)
                if (t[i].equals(k[0])) out.append(k[1]).append(": ").append(t[i + 1]).append('\n');
        return out + "Score (side to move): " + r.score + "\nPV: " + r.line;
    }
    private static int square(String m, int i) { return (m.charAt(i + 1) - '1') * 8 + m.charAt(i) - 'a'; }

    // ---------- engine screens ----------
    private void chooseEngine(int slot) {
        pick = slot;
        picking = true;
        show("Engine Settings");
    }
    private void engineList() {
        if (picking) text("Choose: " + SLOT_LABEL[pick], 16);
        List<String> specs = new ArrayList<>(installed().keySet());
        String stored = spec(pick);
        if (stored.startsWith("root:")) specs.add(stored);
        for (String s : specs) item(engineName(s) + (s.equals(stored) ? "  *" : ""), () -> { viewSpec = s; show("Engine"); });
        item("Root file…", () -> ask("Engine path", "/sdcard/Download/stockfish", path -> {
            viewSpec = "root:" + path;
            show("Engine");
        }));
        item("Exit", () -> show(picking ? back(pick) : "main"));
    }
    private static String back(int slot) { return slot == ANALYSIS ? "Analysis" : "New Game"; }
    private void closeProbe() {
        if (probe != null) probe.close();
        probe = null;
    }
    private String deviceLine() {
        ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
        ((ActivityManager) getSystemService(ACTIVITY_SERVICE)).getMemoryInfo(memory);
        return Build.MODEL + " | " + Runtime.getRuntime().availableProcessors() + " cores | "
                + (memory.totalMem / (1024 * 1024)) + " MB RAM";
    }
    private void enginePage() {
        final String spec = viewSpec;
        final int slot = pick;
        text(engineName(spec), 20);
        text(deviceLine(), 13);
        item("Depth (" + SLOT_LABEL[slot] + "): " + (prefs.getInt("depth_" + SLOT[slot], 0) == 0 ? "unlimited" : "" + prefs.getInt("depth_" + SLOT[slot], 0)),
                () -> askNumber("Depth (0 = unlimited)", 0, 99, v -> { prefs.edit().putInt("depth_" + SLOT[slot], v).apply(); refresh(); }));
        item("Think time (" + SLOT_LABEL[slot] + "): " + (prefs.getInt("time_" + SLOT[slot], 1) == 0 ? "unlimited" : prefs.getInt("time_" + SLOT[slot], 1) + " s"),
                () -> askNumber("Think time in seconds (0 = unlimited)", 0, 3600, v -> { prefs.edit().putInt("time_" + SLOT[slot], v).apply(); refresh(); }));
        item("Show engine info: " + state(on("info_" + SLOT[slot])), () -> { flip("info_" + SLOT[slot]); refresh(); });
        if (probe == null) {
            text("  Starting engine...", 14);
            loader.execute(() -> {
                try {
                    Engine loaded = launch(spec);
                    handler.post(() -> {
                        if (isDestroyed() || probe != null || !screen.equals("Engine") || !spec.equals(viewSpec)) { loaded.close(); return; }
                        probe = loaded;
                        refresh();
                    });
                } catch (Exception e) {
                    handler.post(() -> note("Engine failed: " + e.getMessage()));
                }
            });
        } else {
            if (probe.options.isEmpty()) text("  This engine advertises no configurable UCI options.", 14);
            for (Engine.Option o : probe.options) optionItem(spec, o);
            String label = picking ? "Select this engine for " + SLOT_LABEL[slot]
                    : spec.equals(prefs.getString("engine_default", "")) ? "Default engine (this one)" : "Set as default engine";
            item(label, () -> {
                prefs.edit().putString("engine_" + SLOT[slot], spec).apply();
                failed[slot] = false;
                note("Engine ready");
                if (picking) show(back(slot)); else refresh();
            });
        }
        item("Back", () -> show("Engine Settings"));
    }
    private void optionItem(String spec, Engine.Option o) {
        String key = "opt|" + spec + "|" + o.name, value = prefs.getString(key, o.value);
        java.util.function.Consumer<String> set = v -> {
            prefs.edit().putString(key, v).apply();
            for (int i = 0; i < engines.length; i++)
                if (engines[i] != null && spec.equals(engineSpecs[i])) engines[i].option(o.name, v);
            refresh();
        };
        switch (o.type) {
            case "check": item(o.name + ": " + state(value.equals("true")), () -> set.accept(value.equals("true") ? "false" : "true")); break;
            case "spin": item(o.name + ": " + value + "  (" + o.min + ".." + o.max + ")", () -> askNumber(o.name, o.min, o.max, v -> set.accept("" + v))); break;
            case "combo": item(o.name + ": " + value, () -> new AlertDialog.Builder(this)
                    .setItems(o.vars.toArray(new String[0]), (d, i) -> set.accept(o.vars.get(i))).show()); break;
            case "button": item(o.name + "  (tap to trigger)", () -> {
                    for (int i = 0; i < engines.length; i++)
                        if (engines[i] != null && spec.equals(engineSpecs[i])) engines[i].option(o.name, null);
                    probe.option(o.name, null);
                }); break;
            default: item(o.name + ": " + value, () -> ask(o.name, value, set));
        }
    }

    // ---------- menus and commands ----------
    private void sideMenu() {
        String[] rows = {"Commands", "Share PGN", "Share FEN", "Load FEN", "Flip board", "Debug panel: " + state(devOn), "Main menu"};
        Dialog d = new AlertDialog.Builder(this).setItems(rows, (x, i) -> {
            if (i == 0) ask("/help", "", this::run);
            else if (i == 1) share(Core.pgn());
            else if (i == 2) share(Core.fen());
            else if (i == 3) ask("FEN", "", s -> run("/ifen " + s));
            else if (i == 4) { board.flip = !board.flip; stateKey = ""; update(); board.invalidate(); }
            else if (i == 5) setDev(!devOn);
            else show("main");
        }).create();
        d.getWindow().setGravity(Gravity.TOP | Gravity.RIGHT);
        d.show();
    }
    private void openAnalysis(String fen) {
        String error = Core.check(fen);
        if (!error.isEmpty()) { note(error); return; }
        cancelSearch();
        Core.useReview(true);
        Core.loadFen(fen);
        infoText = "";
        show("Analysis");
    }
    private void loadSan(String moves) {
        cancelSearch();
        Core.useReview(true);
        Core.start(0, 0, "");
        for (String m : moves.split("\\s+"))
            if (!m.isEmpty() && !Core.text(m)) { note("Illegal move: " + m); break; }
        infoText = "";
        stateKey = "";
        show("Analysis");
    }
    private void run(String line) {
        String[] w = line.trim().split("\\s+", 2);
        String cmd = w[0], arg = w.length > 1 ? w[1] : "";
        boolean playing = screen.equals("Game") || screen.equals("Analysis");
        switch (cmd) {
            case "/n": case "/new": show("New Game"); break;
            case "/s": pick = DEFAULT; picking = false; show("Engine Settings"); break;
            case "/theme": show("Theme"); break;
            case "/gm": show("Game rules"); break;
            case "/exit": show("main"); break;
            case "/help": message("Help", HELP); break;
            case "/debug": case "/loglevel": case "/log": setDev(!devOn); break;
            case "/flip": board.flip = !board.flip; break;
            case "/fen": message("FEN", Core.fen()); break;
            case "/san": message("SAN", Core.pgn()); break;
            case "/e": if (arg.isEmpty()) openEditor(); else openAnalysis(arg); break;
            case "/ifen": openAnalysis(arg); break;
            case "/isan": loadSan(arg); break;
            default:
                if (!playing) { note("Open a game first"); break; }
                gameCommand(cmd, arg, line.trim());
        }
        stateKey = "";
        update();
        board.invalidate();
    }
    private void gameCommand(String cmd, String arg, String line) {
        boolean analysis = screen.equals("Analysis");
        boolean pve = !analysis && gameMode.equals("PvE"), eve = !analysis && gameMode.equals("EvE");
        switch (cmd) {
            case "/undo": case "/redo":
                if (eve || !analysis && !on("undo")) { note("Undo/Redo is not available."); break; }
                cancelSearch();
                if (cmd.equals("/undo")) { if (pve) Core.undoFor(gameHumanWhite); else Core.undo(); }
                else if (pve) Core.redoFor(gameHumanWhite); else Core.redo();
                break;
            case "/r": case "/resign":
                if (analysis || eve) note("Resigning isn't available here.");
                else confirm("Resign the game?", () -> { cancelSearch(); Core.resign(pve ? gameHumanWhite : Core.whiteToMove()); });
                break;
            case "/d": case "/draw":
                if (analysis || !gameMode.equals("PvP")) note("Draw offers are only available between two players.");
                else confirm("Offer a draw?", Core::draw);
                break;
            case "/a": case "/eval": if (analysis) evaluate(); else note("Evaluation is in the Analysis screen."); break;
            case "/hint": if (!analysis && !eve && on("hints")) hint(); else note("Hints are not available."); break;
            case "/sendraw":
                Engine target = engines[analysis ? ANALYSIS : DEFAULT];
                if (target == null) target = engines[PVE];
                if (target == null) note("No engine is running");
                else if (thinking) note("The engine is thinking.");
                else target.raw(arg);
                break;
            default:
                if (engineToMove()) note("Wait for the engine's move.");
                else { cancelSearch(); if (!Core.text(line)) note("Unknown command or illegal move"); }
        }
        selected = promoteFrom = -1;
    }
    private void share(String s) {
        startActivity(Intent.createChooser(new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, s), null));
    }
    private void setDev(boolean on) {
        devOn = on;
        Core.devMode(on, new java.io.File(getFilesDir(), "debug.log").getPath());
        refresh();
    }

    // ---------- theme, puzzles, analysis setup ----------
    private void applyTheme() {
        board.light = prefs.getInt("light", 0);
        board.dark = prefs.getInt("dark", 0);
        board.whitePiece = prefs.getInt("wp", 0xFFF5F5F5);
        board.blackPiece = prefs.getInt("bp", 0xFF141414);
        board.shape = prefs.getInt("shape", 0);
        board.coords = on("coords");
    }
    // a still picture: nothing here touches a game
    private void preview(String pieces) {
        board.pieces = pieces;
        board.selected = board.lastFrom = board.lastTo = board.check = board.hintFrom = board.hintTo = -1;
        Arrays.fill(board.dots, false);
        body.addView(board);
        board.invalidate();
    }
    private void themeScreen() {
        preview(START);
        color("Square (light)", "light");
        color("Square (dark)", "dark");
        color("Piece (white)", "wp");
        color("Piece (black)", "bp");
        String[] shapes = {"normal", "letter", "blindfold"};
        item("Piece shape: " + shapes[board.shape], () -> { prefs.edit().putInt("shape", (board.shape + 1) % 3).apply(); refresh(); });
        item("Show coordinates: " + state(board.coords), () -> { flip("coords"); refresh(); });
        item("Reset colors", () -> { prefs.edit().remove("light").remove("dark").remove("wp").remove("bp").apply(); refresh(); });
        item("Next board colors", () -> { board.nextTheme(); prefs.edit().putInt("theme", board.theme).apply(); });
        item("Exit", () -> show("main"));
    }
    private void color(String name, String key) {
        int now = prefs.getInt(key, 0);
        item(name + ": " + (now == 0 ? "default" : String.format(Locale.ROOT, "#%06X", now & 0xFFFFFF)), () -> ask(name + " (hex)", "", v -> {
            try { prefs.edit().putInt(key, 0xFF000000 | Integer.parseInt(v.replace("#", ""), 16)).apply(); refresh(); }
            catch (NumberFormatException e) { note("Invalid color"); }
        }));
    }
    private void puzzleMenu() {
        item("Start", this::nextPuzzle);
        item("Difficulty", () -> new AlertDialog.Builder(this).setItems(new String[]{"Easiest", "Easier", "Normal", "Harder", "Hardest"},
                (d, i) -> Core.setFilter(-2, i)).show());
        item("Theme", () -> {
            String[] lines = Core.themes().split("\n"), names = new String[lines.length + 1];
            names[0] = "All";
            for (int i = 0; i < lines.length; i++) names[i + 1] = lines[i].split(":", 2)[1];
            new AlertDialog.Builder(this).setItems(names, (d, i) ->
                    Core.setFilter(i == 0 ? -1 : Integer.parseInt(lines[i - 1].split(":")[0]), -1)).show();
        });
        item("Statistics", () -> message("Statistics", Core.stats()));
        boolean generating = prefs.getBoolean("generate", false);
        item("Generate in background: " + state(generating), () -> {
            if (!Core.puzzlesReady()) { note("Loading puzzles..."); return; }
            prefs.edit().putBoolean("generate", !generating).apply();
            Core.generate(!generating);
            refresh();
        });
        item("Exit", () -> show("main"));
    }
    private void analysisSetup() {
        item("Start position", () -> { cancelSearch(); Core.useReview(true); Core.start(0, 0, ""); infoText = ""; show("Analysis"); });
        item("Load FEN", () -> ask("FEN", "", this::openAnalysis));
        item("Load SAN moves", () -> ask("e4 e5 Nf3", "", this::loadSan));
        item("Choose engine: " + engineName(spec(ANALYSIS)), () -> chooseEngine(ANALYSIS));
        item("Exit", () -> show("main"));
    }

    // ---------- editor ----------
    private void openEditor() {
        String fen = prefs.getString("custom", "");
        loadEditor(fen.isEmpty() ? "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1" : fen);
        armed = 0;
        picked = -1;
        show("Edit board");
    }
    private void loadEditor(String fen) {
        Core.placementOf(fen).getChars(0, 64, edit, 0);
        String[] f = fen.split(" ");
        editSide = f.length > 1 ? f[1] : "w";
        String rights = f.length > 2 ? f[2] : "-";
        for (int i = 0; i < 4; i++) castle[i] = rights.indexOf("KQkq".charAt(i)) >= 0;
    }
    private String editFen() {
        StringBuilder f = new StringBuilder();
        for (int rank = 7; rank >= 0; rank--) {
            int empty = 0;
            for (int file = 0; file < 8; file++) {
                char c = edit[rank * 8 + file];
                if (c == '.') { empty++; continue; }
                if (empty > 0) f.append(empty);
                empty = 0;
                f.append(c);
            }
            if (empty > 0) f.append(empty);
            if (rank > 0) f.append('/');
        }
        StringBuilder rights = new StringBuilder();
        for (int i = 0; i < 4; i++) if (castle[i]) rights.append("KQkq".charAt(i));
        return f + " " + editSide + " " + (rights.length() == 0 ? "-" : rights) + " - 0 1";
    }
    private void editSquare(int sq) {
        if (armed == '.') edit[sq] = '.';
        else if (armed != 0) edit[sq] = armed;
        else if (picked >= 0) {
            if (picked != sq) { edit[sq] = edit[picked]; edit[picked] = '.'; }
            picked = -1;
        } else if (edit[sq] != '.') picked = sq;
        refresh();
    }
    private void arm(char piece) {
        armed = armed == piece ? 0 : piece;
        picked = -1;
        refresh();
    }
    private void editor() {
        if (castlingPanel) {
            text("Castling rights (raw permissions)", 16);
            String[] names = {"White O-O", "White O-O-O", "Black O-O", "Black O-O-O"};
            for (int i = 0; i < 4; i++) {
                final int index = i;
                item(names[i] + ": " + state(castle[i]), () -> { castle[index] = !castle[index]; refresh(); });
            }
            item("Exit", () -> { castlingPanel = false; refresh(); });
            return;
        }
        preview(new String(edit));
        board.selected = picked;
        board.onSquare = this::editSquare;
        for (String pieces : new String[]{"KQRBNP", "kqrbnp"}) {
            String[] names = new String[6];
            for (int i = 0; i < 6; i++) names[i] = armed == pieces.charAt(i) ? "[" + pieces.charAt(i) + "]" : "" + pieces.charAt(i);
            row(names, i -> arm(pieces.charAt(i)));
        }
        row(new String[]{armed == '.' ? "[Trash]" : "Trash", "ClearAll", "Reset", "ImportFEN"}, i -> {
            if (i == 0) arm('.');
            else if (i == 1) confirm("Clear the board?", () -> { Arrays.fill(edit, '.'); Arrays.fill(castle, false); });
            else if (i == 2) confirm("Reset to the starting position?", () -> {
                loadEditor("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1");
                armed = 0;
                picked = -1;
            });
            else ask("FEN", "", v -> {
                String error = Core.check(v);
                if (error.isEmpty()) { loadEditor(v); refresh(); } else note(error);
            });
        });
        row(new String[]{"Save", "Castling", "Exit"}, i -> {
            if (i == 0) {
                String fen = editFen(), error = Core.check(fen);
                if (!error.isEmpty()) { note(error); return; }
                prefs.edit().putString("custom", fen.equals("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1") ? "" : fen).apply();
                note("Position saved.");
            } else if (i == 1) { castlingPanel = true; refresh(); }
            else show("New Game");
        });
        item("Side to move: " + (editSide.equals("w") ? "White" : "Black"), () -> { editSide = editSide.equals("w") ? "b" : "w"; refresh(); });
        if (armed == '.') text("Armed: Trash", 14);
        else if (armed != 0) text("Armed: " + (Character.isUpperCase(armed) ? "White " : "Black ") + Character.toUpperCase(armed), 14);
        confirmRow();
    }

    // ---------- notifications drawn by the app ----------
    private void note(String s) {
        notice = s;
        handler.removeCallbacks(hideNotice);
        handler.postDelayed(hideNotice, 3500);
        drawNotice();
    }
    private void drawNotice() {
        if (noticeView == null) return;
        noticeView.setText("> " + notice);
        noticeView.setVisibility(notice.isEmpty() ? View.GONE : View.VISIBLE);
    }
    private final Runnable hideNotice = () -> { notice = ""; drawNotice(); };

    // ---------- lifecycle ----------
    private final Runnable tick = new Runnable() {
        @Override public void run() {
            if (status != null) {
                update();
                if (screen.equals("Game") && engineToMove() && !thinking && Core.result().equals("*")) {
                    int slot = gameMode.equals("PvE") ? PVE : Core.whiteToMove() ? WHITE : BLACK;
                    if (!failed[slot]) think(slot, PLAY);
                }
            }
            if (devOn) dev.setText(Core.devInfo());
            handler.postDelayed(this, 200);
        }
    };
    @Override public void onBackPressed() {
        if (screen.equals("main")) finish();
        else if (castlingPanel) { castlingPanel = false; refresh(); }
        else if (screen.equals("Engine")) show("Engine Settings");
        else if (screen.equals("Engine Settings") && picking) show(back(pick));
        else if (screen.equals("Game rules") || screen.equals("Time control") || screen.equals("Edit board")) show("New Game");
        else show("main");
    }
    @Override protected void onStart() {
        super.onStart();
        if (prefs.getBoolean("generate", false)) Core.generate(true);
    }
    @Override protected void onResume() {
        super.onResume();
        resumed = true;
        if (screen.equals("Game")) Core.resume();
        handler.post(tick);
    }
    @Override protected void onPause() {
        super.onPause();
        resumed = false;
        handler.removeCallbacks(tick);
        cancelSearch();
        Core.pause();
        prefs.edit().putString("game", Core.save()).putString("mode", mode).putString("gameMode", gameMode)
                .putBoolean("humanWhite", humanWhite).putBoolean("gameHumanWhite", gameHumanWhite)
                .putBoolean("autoFlip", autoFlip).putBoolean("flip", board.flip).apply();
    }
    @Override protected void onStop() {
        Core.generate(false);
        super.onStop();
    }
    @Override protected void onDestroy() {
        handler.removeCallbacksAndMessages(null);
        closeProbe();
        for (Engine e : engines) if (e != null) e.close();
        loader.shutdown();
        super.onDestroy();
    }
}
