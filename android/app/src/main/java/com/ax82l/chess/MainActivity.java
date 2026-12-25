package com.ax82l.chess;
import android.app.*;
import android.content.*;
import android.graphics.Typeface;
import android.os.*;
import android.view.*;
import android.widget.*;

// Screens follow terminal/src/menu_ui.cpp and terminal_ui.cpp: same names, same order.
public class MainActivity extends Activity {
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final java.util.concurrent.ExecutorService worker = java.util.concurrent.Executors.newSingleThreadExecutor();
    private Engine engine;
    private String engineName = "none", screen = "main", mode = "PvP", ended;
    private final Engine[] sides = new Engine[2];   // EvE: white, black
    private final String[] sideNames = {"none", "none"};
    private int pickSide = -1;
    private char armed = 'P';
    private final char[] edit = new char[64];
    private String editSide = "w";
    private boolean generating, thinking, humanWhite = true, autoFlip, devOn;
    private BoardView board;
    private LinearLayout body;
    private TextView status, info, dev;
    private SharedPreferences prefs;

    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        prefs = getPreferences(MODE_PRIVATE);
        board = new BoardView(this);
        board.theme = prefs.getInt("theme", 0);
        Core.rules(on("three"), on("fifty"));
        String saved = prefs.getString("game", null);
        if (saved == null) Core.start(0, 0); else Core.load(saved);
        try (java.io.InputStream in = getAssets().open("seed_puzzles.txt")) {
            java.io.File seed = new java.io.File(getFilesDir(), "seed.txt");
            java.nio.file.Files.copy(in, seed.toPath(), java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            Core.openPuzzles(getFilesDir().getPath(), seed.getPath());
        } catch (java.io.IOException e) { toast("تعذر تحميل الألغاز"); }
        show("main");
    }
    private boolean on(String key) { return prefs.getBoolean(key, true); }
    private void flip(String key) { prefs.edit().putBoolean(key, !on(key)).apply(); }
    private static String state(boolean v) { return v ? "ON" : "OFF"; }

    private TextView text(String s, int size) {
        TextView t = new TextView(this);
        t.setText(s);
        t.setTextSize(size);
        t.setTextColor(0xFFDDDDDD);
        t.setTypeface(Typeface.MONOSPACE);
        t.setPadding(24, 8, 24, 8);
        t.setTextDirection(View.TEXT_DIRECTION_LTR);
        body.addView(t);
        return t;
    }
    private void item(String label, Runnable action) {
        TextView t = text("  " + label, 18);
        t.setPadding(24, 24, 24, 24);
        t.setOnClickListener(v -> action.run());
    }
    private void refresh() { show(screen); }
    private void show(String name) {
        screen = name;
        board.editor = null;
        board.preview = null;
        applyTheme();
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(0xFF101010);
        root.setFitsSystemWindows(true);
        LinearLayout bar = new LinearLayout(this);
        TextView title = new TextView(this);
        title.setText("Chess  ›  " + name);
        title.setTextColor(0xFF66FF66);
        title.setTextSize(18);
        title.setPadding(24, 24, 24, 24);
        bar.addView(title, new LinearLayout.LayoutParams(0, -2, 1));
        Button dots = new Button(this);
        dots.setText("⋮");
        dots.setOnClickListener(v -> sideMenu());
        bar.addView(dots);
        root.addView(bar);
        ScrollView scroll = new ScrollView(this);
        body = new LinearLayout(this);
        body.setOrientation(LinearLayout.VERTICAL);
        scroll.addView(body);
        root.addView(scroll, new LinearLayout.LayoutParams(-1, 0, 1));
        dev = new TextView(this);
        dev.setTextColor(0xFF66FF66);
        dev.setTextSize(11);
        if (devOn) root.addView(dev);
        status = info = null;
        switch (name) {
            case "main": mainMenu(); break;
            case "New Game": newGame(); break;
            case "Game rules": rules(); break;
            case "Time control": timeControl(); break;
            case "Engine Settings": engineSettings(); break;
            case "Game": case "Puzzles": case "Analysis": boardScreen(); break;
            case "Theme": themeScreen(); break;
            case "Puzzle menu": puzzleMenu(); break;
            case "Analysis setup": analysisSetup(); break;
            case "Edit board": editor(); break;
        }
        setContentView(root);
    }
    private void mainMenu() {
        item("Continue game", () -> show("Game"));
        item("New Game", () -> show("New Game"));
        item("Analysis", () -> show("Analysis setup"));
        item("Puzzles", () -> show("Puzzle menu"));
        item("Theme", () -> show("Theme"));
        item("Engine Settings", () -> show("Engine Settings"));
        item("Help", () -> message("Help", Core.text_lines(true)));
        item("About", () -> message("About", Core.text_lines(false) + "\nStockfish 19 — GPL-3.0"));
        item("Exit", this::finish);
    }
    private void message(String title, String s) { new AlertDialog.Builder(this).setTitle(title).setMessage(s).show(); }
    private void newGame() {
        LinearLayout modes = new LinearLayout(this);
        for (String m : new String[]{"PvP", "PvE", "EvE"}) {
            Button b = new Button(this);
            b.setText(m.equals(mode) ? "[ " + m + " ]" : m);
            b.setOnClickListener(v -> { mode = m; refresh(); });
            modes.addView(b, new LinearLayout.LayoutParams(0, -2, 1));
        }
        body.addView(modes);
        item("Play", () -> {
            if (mode.equals("PvE") && engine == null || mode.equals("EvE") && (sides[0] == null && engine == null || sides[1] == null && engine == null)) { toast("Choose engine first"); return; }
            ended = null;
            Core.blackTime(prefs.getBoolean("same", true) ? -1 : prefs.getInt("bmin", 10), prefs.getInt("binc", 0));
            if (prefs.getBoolean("timed", false)) Core.start(prefs.getInt("min", 10), prefs.getInt("inc", 0));
            else Core.start(0, 0);
            board.flip = mode.equals("PvE") && !humanWhite;
            show("Game");
        });
        item("Game rules", () -> show("Game rules"));
        item("Time control: " + (prefs.getBoolean("timed", false) ? prefs.getInt("min", 10) + "+" + prefs.getInt("inc", 0) : "Unlimited"), () -> show("Time control"));
        if (mode.equals("PvP")) item("Flip board: " + state(autoFlip), () -> { autoFlip = !autoFlip; refresh(); });
        else if (mode.equals("PvE")) item("Engine: " + engineName, () -> { pickSide = -1; chooseEngine(); });
        else {
            item("White: " + sideNames[0], () -> { pickSide = 0; chooseEngine(); });
            item("Black: " + sideNames[1], () -> { pickSide = 1; chooseEngine(); });
        }
        item("Edit board", this::openEditor);
        if (mode.equals("PvE")) item("Play as: " + (humanWhite ? "White" : "Black"), () -> { humanWhite = !humanWhite; refresh(); });
        item("Exit", () -> show("main"));
    }
    private void rules() {
        String[][] rows = {{"legal", "Show legal moves"}, {"fifty", "Fifty-move rule"}, {"three", "Threefold repetition"}, {"hints", "Hints"}, {"undo", "Undo/Redo"}};
        for (String[] r : rows) item(r[1] + ": " + state(on(r[0])), () -> { flip(r[0]); Core.rules(on("three"), on("fifty")); refresh(); });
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
    private void number(String label, String key, int fallback, int low, int high) {
        item(label + ": " + prefs.getInt(key, fallback), () -> {
            EditText in = new EditText(this);
            in.setInputType(android.text.InputType.TYPE_CLASS_NUMBER);
            new AlertDialog.Builder(this).setTitle(label).setView(in).setPositiveButton("OK", (d, w) -> {
                try {
                    prefs.edit().putInt(key, Math.max(low, Math.min(high, Integer.parseInt(in.getText().toString())))).apply();
                    if (engine != null) options(engine);
                    refresh();
                } catch (NumberFormatException e) { toast("Invalid number"); }
            }).show();
        });
    }
    private void engineSettings() {
        item("Engine: " + engineName, this::chooseEngine);
        number("Depth (0 = unlimited)", "depth", 0, 0, 99);
        number("Think time (s)", "play", 1, 1, 15);
        number("White think time (s, EvE)", "play0", 1, 1, 15);
        number("Black think time (s, EvE)", "play1", 1, 1, 15);
        number("Threads", "threads", 1, 1, 8);
        number("Hash (MB)", "hash", 64, 1, 1024);
        item("Show engine info: " + state(on("showInfo")), () -> { flip("showInfo"); refresh(); });
        item("Exit", () -> show("main"));
    }
    private void themeScreen() {
        detach();
        int w = getResources().getDisplayMetrics().widthPixels;
        body.addView(board, w, w);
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
    private void detach() { if (board.getParent() != null) ((ViewGroup) board.getParent()).removeView(board); }
    private void boardScreen() {
        detach();
        board.showMoves = on("legal");
        board.clearSelection();
        status = text("", 16);
        int w = getResources().getDisplayMetrics().widthPixels;
        body.addView(board, w, w);
        if (screen.equals("Puzzles")) {
            item("Hint", Core::hint);
            item("Show solution", Core::reveal);
            item("Next puzzle", () -> { Core.nextPuzzle(); refresh(); });
        } else {
            if (on("undo")) {
                item("Undo", () -> { Core.undo(); if (mode.equals("PvE")) Core.undo(); ended = null; });
                item("Redo", () -> { Core.redo(); if (mode.equals("PvE")) Core.redo(); });
            }
            if (screen.equals("Analysis")) item("Analyze", () -> think(false));
            else {
                item("Stop", () -> { if (engine != null) engine.stop(); });
                if (on("hints")) item("Hint", () -> think(false));
                item("Resign", () -> ended = Core.fen().contains(" w ") ? "0-1" : "1-0");
                item("Draw", () -> ended = "1/2-1/2");
                item("New game", () -> show("New Game"));
            }
        }
        item("Exit", () -> show("main"));
        info = text("", 13);
    }
    private void sideMenu() {
        String[] rows = {"Commands", "Share PGN", "Share FEN", "Load FEN", "Flip board", "Debug panel: " + state(devOn), "Main menu"};
        Dialog d = new AlertDialog.Builder(this).setItems(rows, (x, i) -> {
            if (i == 0) commands();
            else if (i == 1) share(Core.pgn());
            else if (i == 2) share(Core.fen());
            else if (i == 3) ask("FEN", s -> { String err = Core.loadFen(s); if (!err.isEmpty()) toast(err); else { ended = null; mode = "PvP"; show("Analysis"); } });
            else if (i == 4) { board.flip = !board.flip; board.invalidate(); }
            else if (i == 5) setDev(!devOn);
            else show("main");
        }).create();
        d.getWindow().setGravity(Gravity.TOP | Gravity.RIGHT);
        d.show();
    }
    private void commands() { ask("/help", this::run); }
    private void ask(String title, java.util.function.Consumer<String> done) {
        EditText in = new EditText(this);
        new AlertDialog.Builder(this).setTitle(title).setView(in)
            .setPositiveButton("OK", (d, w) -> done.accept(in.getText().toString().trim())).show();
    }
    private void run(String line) {
        String[] w = line.split("\\s+", 2);
        String cmd = w[0], arg = w.length > 1 ? w[1] : "";
        switch (cmd) {
            case "/undo": Core.undo(); break;
            case "/redo": case "/r": Core.redo(); break;
            case "/n": case "/new": show("New Game"); break;
            case "/flip": board.flip = !board.flip; break;
            case "/d": case "/draw": ended = "1/2-1/2"; break;
            case "/fen": message("FEN", Core.fen()); break;
            case "/e": case "/ifen":
                if (arg.isEmpty()) { openEditor(); break; }
                String error = Core.loadFen(arg);
                if (!error.isEmpty()) toast(error); else { ended = null; show("Analysis"); }
                break;
            case "/san": message("SAN", Core.pgn()); break;
            case "/isan":
                for (String m : arg.split("\\s+"))
                    if (!m.isEmpty() && !Core.text(m)) { toast("Illegal move: " + m); break; }
                break;
            case "/s": show("Engine Settings"); break;
            case "/sendraw":
                if (engine == null) toast("Choose engine first");
                else { Engine e = engine; worker.execute(() -> { try { e.raw(arg); } catch (java.io.IOException ignored) { } }); }
                break;
            case "/eval": case "/a": think(false); break;
            case "/hint": if (on("hints")) think(false); break;
            case "/theme": show("Theme"); break;
            case "/gm": show("Game rules"); break;
            case "/exit": show("main"); break;
            case "/help": message("Help", Core.text_lines(true)); break;
            case "/debug": case "/loglevel": case "/log": setDev(!devOn); break;
            default: if (!Core.text(line)) toast("Unknown command or illegal move");
        }
        board.clearSelection();
    }
    private void applyTheme() {
        board.light = prefs.getInt("light", 0);
        board.dark = prefs.getInt("dark", 0);
        board.whitePiece = prefs.getInt("wp", 0xFFF5F5F5);
        board.blackPiece = prefs.getInt("bp", 0xFF141414);
        board.shape = prefs.getInt("shape", 0);
        board.coords = on("coords");
    }
    private void color(String label, String key) {
        int now = prefs.getInt(key, 0);
        item(label + ": " + (now == 0 ? "default" : String.format("#%06X", now & 0xFFFFFF)), () -> ask(label + " (hex)", v -> {
            try { prefs.edit().putInt(key, 0xFF000000 | Integer.parseInt(v.replace("#", ""), 16)).apply(); refresh(); }
            catch (NumberFormatException e) { toast("Invalid color"); }
        }));
    }
    private void preset(String minutes, String increment) {
        String[] rows = Core.presets().split("\n");
        new AlertDialog.Builder(this).setItems(rows, (d, i) -> {
            String[] t = rows[i].substring(rows[i].lastIndexOf(' ') + 1).split("\\+");
            prefs.edit().putInt(minutes, Integer.parseInt(t[0])).putInt(increment, Integer.parseInt(t[1])).apply();
            refresh();
        }).show();
    }
    private void puzzleMenu() {
        item("Start", () -> { if (Core.nextPuzzle()) show("Puzzles"); else toast("No puzzle found"); });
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
        item("Generate in background: " + state(generating), () -> { generating = !generating; Core.generate(generating); refresh(); });
        item("Exit", () -> show("main"));
    }
    private void analysisSetup() {
        item("Start position", () -> { ended = null; Core.start(0, 0); show("Analysis"); });
        item("Load FEN", () -> ask("FEN", v -> run("/ifen " + v)));
        item("Load SAN moves", () -> ask("e4 e5 Nf3", v -> { ended = null; Core.start(0, 0); show("Analysis"); run("/isan " + v); }));
        item("Exit", () -> show("main"));
    }
    private void openEditor() {
        String pieces = Core.pieces();
        pieces.getChars(0, 64, edit, 0);
        show("Edit board");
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
        String castle = (edit[4] == 'K' && edit[7] == 'R' ? "K" : "") + (edit[4] == 'K' && edit[0] == 'R' ? "Q" : "")
                + (edit[60] == 'k' && edit[63] == 'r' ? "k" : "") + (edit[60] == 'k' && edit[56] == 'r' ? "q" : "");
        return f + " " + editSide + " " + (castle.isEmpty() ? "-" : castle) + " - 0 1";
    }
    private void editor() {
        detach();
        board.preview = edit;
        board.editor = sq -> edit[sq] = armed;
        int w = getResources().getDisplayMetrics().widthPixels;
        body.addView(board, w, w);
        item("Armed: " + (armed == '.' ? "Trash" : "" + armed), () -> {
            String all = "PNBRQKpnbrqk.";
            String[] names = {"White P", "White N", "White B", "White R", "White Q", "White K", "Black P", "Black N", "Black B", "Black R", "Black Q", "Black K", "Trash"};
            new AlertDialog.Builder(this).setItems(names, (d, i) -> { armed = all.charAt(i); refresh(); }).show();
        });
        item("Side to move: " + (editSide.equals("w") ? "White" : "Black"), () -> { editSide = editSide.equals("w") ? "b" : "w"; refresh(); });
        item("ClearAll", () -> { java.util.Arrays.fill(edit, '.'); refresh(); });
        item("Reset", () -> { "RNBQKBNRPPPPPPPP................................pppppppprnbqkbnr".getChars(0, 64, edit, 0); refresh(); });
        item("ImportFEN", () -> ask("FEN", v -> { String e = Core.loadFen(v); if (e.isEmpty()) openEditor(); else toast(e); }));
        item("Save", () -> {
            String e = Core.loadFen(editFen());
            if (!e.isEmpty()) { toast(e); return; }
            ended = null;
            toast("Position saved.");
            show("Analysis");
        });
        item("Exit", () -> show("New Game"));
    }
    private void setDev(boolean on) {
        devOn = on;
        Core.devMode(on, new java.io.File(getFilesDir(), "debug.log").getPath());
        refresh();
    }
    private void share(String s) {
        startActivity(Intent.createChooser(new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, s), null));
    }
    private void toast(String s) { Toast.makeText(this, s, Toast.LENGTH_LONG).show(); }
    private void options(Engine target) {
        int threads = prefs.getInt("threads", 1), hash = prefs.getInt("hash", 64);
        target.depth = prefs.getInt("depth", 0);
        worker.execute(() -> {
            try { target.option("Threads", threads); target.option("Hash", hash); }
            catch (java.io.IOException ignored) { }
        });
    }
    private boolean engineTurn() {
        if (!screen.equals("Game") || ended != null || !Core.status().startsWith("*")) return false;
        boolean white = Core.fen().contains(" w ");
        return mode.equals("EvE") || mode.equals("PvE") && white != humanWhite;
    }
    private final Runnable tick = new Runnable() {
        @Override public void run() {
            if (status != null) status.setText(ended != null ? ended : Core.status());
            if (autoFlip && screen.equals("Game") && mode.equals("PvP")) board.flip = Core.fen().contains(" b ");
            board.invalidate();
            if (devOn) dev.setText(Core.devInfo());
            if (!thinking && engineTurn() && (engine != null || mode.equals("EvE") && sides[Core.fen().contains(" w ") ? 0 : 1] != null)) think(true);
            handler.postDelayed(this, 200);
        }
    };
    private static String describe(Engine.Reply r) {
        String[] t = r.info.split(" ");
        StringBuilder out = new StringBuilder();
        String[][] keys = {{"depth", "Depth"}, {"seldepth", "SelDepth"}, {"time", "Time (ms)"}, {"nodes", "Nodes"}, {"nps", "NPS"}, {"hashfull", "Hash"}, {"tbhits", "TB hits"}};
        for (String[] k : keys)
            for (int i = 0; i + 1 < t.length; i++)
                if (t[i].equals(k[0])) out.append(String.format("%-11s%s\n", k[1], t[i + 1]));
        return out + "Score      " + r.score + " (side to move)\nPV         " + r.line;
    }
    private void think(boolean play) {
        if (engine == null && !(play && mode.equals("EvE"))) { toast("Choose engine first"); return; }
        if (thinking) return;
        thinking = true;
        final int side = Core.fen().contains(" w ") ? 0 : 1;
        final boolean eve = play && mode.equals("EvE") && sides[side] != null;
        final Engine used = eve ? sides[side] : engine;
        final String fen = Core.fen();
        final int seconds = prefs.getInt(eve ? "play" + side : "play", 1);
        worker.execute(() -> {
            try {
                Engine.Reply r = used.search(fen, seconds * 1000);
                handler.post(() -> {
                    thinking = false;
                    if (!fen.equals(Core.fen())) return;
                    if (info != null) info.setText(on("showInfo") || !play ? describe(r) : "");
                    if (play && engineTurn() && r.best.length() >= 4) {
                        String b = r.best;
                        Core.move(square(b, 0), square(b, 2), b.length() > 4 ? "  nbrq".indexOf(b.charAt(4)) : 0);
                        board.clearSelection();
                    }
                });
            } catch (Exception e) {
                handler.post(() -> {
                    thinking = false;
                    if (used == engine) { engine = null; engineName = "none"; }
                    for (int i = 0; i < 2; i++) if (sides[i] == used) { sides[i] = null; sideNames[i] = "none"; }
                    used.close(); ended = "Engine stopped";
                });
            }
        });
    }
    private static int square(String m, int i) { return (m.charAt(i + 1) - '1') * 8 + m.charAt(i) - 'a'; }
    private void chooseEngine() {
        java.util.Map<String, String> found = Oex.find(this);
        java.util.List<String> names = new java.util.ArrayList<>(found.keySet());
        java.io.File sf = new java.io.File(getApplicationInfo().nativeLibraryDir, "libstockfish.so");
        if (sf.exists()) { found.put("Stockfish 19", sf.getPath()); names.add("Stockfish 19"); }
        names.add("ملف بصلاحية الروت…");
        new AlertDialog.Builder(this).setItems(names.toArray(new String[0]), (d, i) -> {
            if (i < found.size()) { picked = names.get(i); load(() -> new Engine(found.get(names.get(i)))); return; }
            EditText input = new EditText(this);
            input.setText("/sdcard/Download/stockfish");
            new AlertDialog.Builder(this).setTitle("مسار المحرك").setView(input).setPositiveButton("تشغيل",
                    (x, w) -> { String path = input.getText().toString().trim(); picked = "root: " + path; load(() -> Engine.root(path)); }).show();
        }).show();
    }
    private String picked;
    private void load(java.util.concurrent.Callable<Engine> factory) {
        final int slot = pickSide;
        final String name = picked;
        worker.execute(() -> {
            try {
                Engine loaded = factory.call();
                handler.post(() -> {
                    if (isDestroyed()) { loaded.close(); return; }
                    Engine old = slot < 0 ? engine : sides[slot];
                    if (old != null) old.close();
                    if (slot < 0) { engine = loaded; engineName = name; }
                    else { sides[slot] = loaded; sideNames[slot] = name; }
                    options(loaded);
                    toast("المحرك جاهز");
                    refresh();
                });
            } catch (Exception e) {
                handler.post(() -> toast("فشل تشغيل المحرك: " + e.getMessage()));
            }
        });
    }
    @Override public void onBackPressed() { if (screen.equals("main")) finish(); else show("main"); }
    @Override protected void onDestroy() {
        if (engine != null) engine.close();
        for (Engine e : sides) if (e != null) e.close();
        Core.generate(false);
        worker.shutdown();
        super.onDestroy();
    }
    @Override protected void onResume() { super.onResume(); handler.post(tick); }
    @Override protected void onPause() { super.onPause();
        handler.removeCallbacks(tick);
        prefs.edit().putString("game", Core.save()).apply();
    }
}
