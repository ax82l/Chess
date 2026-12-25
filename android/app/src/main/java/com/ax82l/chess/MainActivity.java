package com.ax82l.chess;
import android.app.*;
import android.content.Intent;
import android.os.*;
import android.widget.*;
public class MainActivity extends Activity {
    private final Handler handler = new Handler(Looper.getMainLooper());
    private BoardView board;
    private TextView status, dev;
    private boolean devOn;
    private final java.util.concurrent.ExecutorService worker = java.util.concurrent.Executors.newSingleThreadExecutor();
    private Engine engine;            // touched on the main thread only
    private String engineSide;        // "w", "b" or null
    private boolean thinking;
    private TextView analysis;
    private static String side() { return Core.fen().split(" ")[1]; }
    private final Runnable tick = new Runnable() {
        @Override public void run() { status.setText(Core.status()); board.invalidate();
            if (devOn) dev.setText(Core.devInfo());
            if (!thinking && side().equals(engineSide) && Core.status().startsWith("*")) think(true);
            handler.postDelayed(this, 200); }
    };
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setFitsSystemWindows(true);
        status = new TextView(this);
        status.setTextSize(20);
        board = new BoardView(this);
        int width = getResources().getDisplayMetrics().widthPixels;
        root.addView(status);
        root.addView(board, width, width);
        analysis = new TextView(this);
        root.addView(analysis);
        try {
            java.io.File seed = new java.io.File(getFilesDir(), "seed.txt");
            try (java.io.InputStream in = getAssets().open("seed_puzzles.txt")) {
                java.nio.file.Files.copy(in, seed.toPath(), java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            }
            Core.openPuzzles(getFilesDir().getPath(), seed.getPath());
        } catch (java.io.IOException e) { toast("تعذر تحميل الألغاز"); }
        board.theme = getPreferences(MODE_PRIVATE).getInt("theme", 0);
        button(root, "لغز جديد", () -> { engineSide = null; if (!Core.nextPuzzle()) toast("لا يوجد لغز"); board.clearSelection(); });
        button(root, "تلميح", Core::hint);
        button(root, "إظهار الحل", Core::reveal);
        button(root, "قلب الرقعة", () -> { board.flip = !board.flip; board.invalidate(); });
        button(root, "تغيير الثيم", () -> { board.nextTheme(); getPreferences(MODE_PRIVATE).edit().putInt("theme", board.theme).apply(); });
        button(root, "حول", () -> new AlertDialog.Builder(this).setMessage("Chess © 2026 ax82l — GPL-3.0-or-later, no warranty.\nStockfish 19 — GPL-3.0: github.com/official-stockfish/Stockfish").show());
        button(root, "اختيار المحرك", this::chooseEngine);
        button(root, "المحرك يلعب هذا الدور", () -> { if (ready()) engineSide = side(); });
        button(root, "إيقاف لعب المحرك", () -> engineSide = null);
        button(root, "تحليل", () -> { if (ready() && !thinking) think(false); });
        button(root, "لعبة جديدة", this::newGame);
        button(root, "تراجع", () -> {
            Core.undo();
            if (side().equals(engineSide)) Core.undo();
            board.clearSelection();
        });
        button(root, "مشاركة PGN", () -> share(Core.pgn()));
        button(root, "مشاركة FEN", () -> share(Core.fen()));
        button(root, "تحميل FEN", this::loadFen);
        ScrollView scroll = new ScrollView(this);
        scroll.addView(root);
        dev = new TextView(this);
        dev.setTextSize(11);
        dev.setTextColor(0xFF66FF66);
        dev.setBackgroundColor(0xCC000000);
        dev.setTypeface(android.graphics.Typeface.MONOSPACE);
        dev.setTextDirection(android.view.View.TEXT_DIRECTION_LTR);
        dev.setVisibility(android.view.View.GONE);
        button(root, "وضع المطور", () -> setDev(!devOn));
        button(root, "مشاركة معلومات المطور", () -> share(Core.devInfo()));
        FrameLayout layers = new FrameLayout(this);
        layers.setFitsSystemWindows(true);
        layers.addView(scroll);
        layers.addView(dev, new FrameLayout.LayoutParams(-1, -2));
        setContentView(layers);
        android.content.SharedPreferences p = getPreferences(MODE_PRIVATE);
        Core.rules(p.getBoolean("three", true), p.getBoolean("fifty", true));
        String saved = p.getString("game", null);
        if (saved == null) Core.start(0, 0); else Core.load(saved);
        EditText command = new EditText(this);
        command.setHint("e4 ، Nf3 ، /undo ، /new ، /flip");
        root.addView(command);
        button(root, "نفّذ", () -> { run(command.getText().toString().trim()); command.setText(""); });
        button(root, "وقت مخصص", () -> numbers("دقائق", "زيادة بالثواني", 10, 0, (m, i) -> {
            engineSide = null; Core.start(Math.max(1, Math.min(m, 100000)), Math.min(i, 100000)); board.clearSelection(); }));
        button(root, "قوانين التعادل", this::rulesDialog);
        button(root, "خيارات المحرك", () -> numbers("Threads", "Hash MB", p.getInt("threads", 1), p.getInt("hash", 64), (t, h) -> {
            p.edit().putInt("threads", Math.max(1, Math.min(t, 8))).putInt("hash", Math.max(1, Math.min(h, 1024))).apply();
            if (engine != null) options(engine);
        }));
        button(root, "وقت تفكير المحرك", () -> numbers("ثواني اللعب", "ثواني التحليل", p.getInt("play", 1), p.getInt("think", 3), (a, b) ->
            p.edit().putInt("play", Math.max(1, Math.min(a, 15))).putInt("think", Math.max(1, Math.min(b, 15))).apply()));
        button(root, "صعوبة الألغاز", () -> new AlertDialog.Builder(this).setItems(
            new String[]{"أسهل بكثير", "أسهل", "عادي", "أصعب", "أصعب بكثير"}, (d, i) -> Core.setFilter(-2, i)).show());
        button(root, "نوع اللغز", this::themeDialog);
        button(root, "توليد ألغاز (تشغيل/إيقاف)", () -> {
            generating = !generating; Core.generate(generating); toast(generating ? "التوليد يعمل" : "توقف التوليد"); });
    }
    private void button(LinearLayout root, String label, Runnable action) {
        Button b = new Button(this);
        b.setText(label);
        b.setOnClickListener(v -> action.run());
        root.addView(b);
    }
    private boolean generating;
    private interface Two { void accept(int a, int b); }
    private void numbers(String first, String second, int a, int b, Two done) {
        LinearLayout box = new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        EditText[] fields = new EditText[2];
        for (int i = 0; i < 2; i++) {
            TextView label = new TextView(this);
            label.setText(i == 0 ? first : second);
            fields[i] = new EditText(this);
            fields[i].setInputType(android.text.InputType.TYPE_CLASS_NUMBER);
            fields[i].setText(String.valueOf(i == 0 ? a : b));
            box.addView(label);
            box.addView(fields[i]);
        }
        new AlertDialog.Builder(this).setView(box).setPositiveButton("حفظ", (d, w) -> {
            try { done.accept(Integer.parseInt(fields[0].getText().toString()), Integer.parseInt(fields[1].getText().toString())); }
            catch (NumberFormatException e) { toast("رقم غير صحيح"); }
        }).show();
    }
    private void rulesDialog() {
        android.content.SharedPreferences p = getPreferences(MODE_PRIVATE);
        boolean[] on = {p.getBoolean("three", true), p.getBoolean("fifty", true)};
        new AlertDialog.Builder(this).setMultiChoiceItems(new String[]{"تكرار ثلاثي", "قاعدة الخمسين"}, on, (d, i, v) -> {
            on[i] = v;
            p.edit().putBoolean("three", on[0]).putBoolean("fifty", on[1]).apply();
            Core.rules(on[0], on[1]);
        }).setPositiveButton("تم", null).show();
    }
    private void themeDialog() {
        String[] lines = Core.themes().split("\n");
        String[] names = new String[lines.length + 1];
        names[0] = "الكل";
        for (int i = 0; i < lines.length; i++) names[i + 1] = lines[i].split(":", 2)[1];
        new AlertDialog.Builder(this).setItems(names, (d, i) ->
            Core.setFilter(i == 0 ? -1 : Integer.parseInt(lines[i - 1].split(":")[0]), -1)).show();
    }
    private void run(String text) {
        if (text.equals("/debug")) setDev(!devOn);
        else if (text.equals("/undo")) Core.undo();
        else if (text.equals("/new")) { engineSide = null; Core.start(0, 0); }
        else if (text.equals("/flip")) board.flip = !board.flip;
        else if (!Core.text(text)) toast("أمر أو نقلة غير صحيحة");
        board.clearSelection();
    }
    private void setDev(boolean on) {
        devOn = on;
        Core.devMode(on, new java.io.File(getFilesDir(), "debug.log").getPath());
        dev.setVisibility(on ? android.view.View.VISIBLE : android.view.View.GONE);
    }
    private void options(Engine target) {
        android.content.SharedPreferences p = getPreferences(MODE_PRIVATE);
        int threads = p.getInt("threads", 1), hash = p.getInt("hash", 64);
        worker.execute(() -> {
            try { target.option("Threads", threads); target.option("Hash", hash); }
            catch (java.io.IOException ignored) { }
        });
    }
    private void newGame() {
        int[][] times = {{0, 0}, {3, 2}, {5, 0}, {10, 0}, {15, 10}};
        String[] names = {"بدون ساعة", "3+2", "5+0", "10+0", "15+10"};
        new AlertDialog.Builder(this).setItems(names, (d, i) -> {
            engineSide = null;
            Core.start(times[i][0], times[i][1]);
            board.clearSelection();
        }).show();
    }
    private void loadFen() {
        EditText input = new EditText(this);
        new AlertDialog.Builder(this).setTitle("FEN").setView(input).setPositiveButton("تحميل", (d, w) -> {
            engineSide = null;
            String error = Core.loadFen(input.getText().toString().trim());
            if (!error.isEmpty()) Toast.makeText(this, error, Toast.LENGTH_LONG).show();
            board.clearSelection();
        }).show();
    }
    private void share(String text) {
        Intent i = new Intent(Intent.ACTION_SEND).setType("text/plain").putExtra(Intent.EXTRA_TEXT, text);
        startActivity(Intent.createChooser(i, null));
    }
    private boolean ready() {
        if (engine == null) toast("اختر محرك أولاً");
        return engine != null;
    }
    private void toast(String s) { Toast.makeText(this, s, Toast.LENGTH_LONG).show(); }
    private void think(boolean play) {
        thinking = true;
        final int seconds = getPreferences(MODE_PRIVATE).getInt(play ? "play" : "think", play ? 1 : 3);
        final Engine used = engine;
        final String fen = Core.fen();
        worker.execute(() -> {
            try {
                Engine.Reply r = used.search(fen, seconds * 1000);
                handler.post(() -> {
                    thinking = false;
                    if (used != engine || !fen.equals(Core.fen())) return;
                    analysis.setText(r.score + "\n" + r.line);
                    if (play && side().equals(engineSide) && r.best.length() >= 4) {
                        String b = r.best;
                        int promo = b.length() > 4 ? "  nbrq".indexOf(b.charAt(4)) : 0;
                        Core.move(square(b, 0), square(b, 2), promo);
                        board.clearSelection();
                    }
                });
            } catch (Exception e) {
                handler.post(() -> {
                    thinking = false;
                    if (used == engine) { engine = null; engineSide = null; used.close(); toast("توقف المحرك"); }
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
            if (i < found.size()) { load(() -> new Engine(found.get(names.get(i)))); return; }
            EditText input = new EditText(this);
            input.setText("/sdcard/Download/stockfish");
            new AlertDialog.Builder(this).setTitle("مسار المحرك").setView(input).setPositiveButton("تشغيل",
                    (x, w) -> { String path = input.getText().toString().trim(); load(() -> Engine.root(path)); }).show();
        }).show();
    }
    private void load(java.util.concurrent.Callable<Engine> factory) {
        engineSide = null;
        worker.execute(() -> {
            try {
                Engine loaded = factory.call();
                handler.post(() -> {
                    if (isDestroyed()) { loaded.close(); return; }
                    if (engine != null) engine.close();
                    engine = loaded;
                    options(loaded);
                    toast("المحرك جاهز");
                });
            } catch (Exception e) {
                handler.post(() -> toast("فشل تشغيل المحرك: " + e.getMessage()));
            }
        });
    }
    @Override protected void onDestroy() {
        if (engine != null) engine.close();
        worker.shutdown();
        super.onDestroy();
    }
    @Override protected void onResume() { super.onResume(); handler.post(tick); }
    @Override protected void onPause() { super.onPause(); handler.removeCallbacks(tick);
        getPreferences(MODE_PRIVATE).edit().putString("game", Core.save()).apply();
        generating = false; Core.generate(false);
    }
}
