// Engine.java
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
import java.io.*;
import java.util.*;
import java.util.concurrent.*;

// One UCI process with its own thread, so one engine's search never blocks another.
final class Engine {
    static final class Reply { String best = "", score = "", line = "", info = ""; }
    static final class Option {
        String name, type = "string", value = "";
        int min, max;
        final List<String> vars = new ArrayList<>();
    }
    interface Done { void done(Reply reply, Exception error); }

    final List<Option> options = new ArrayList<>();
    private final Process process;
    private final BufferedReader in;
    private final Writer out;
    private final ExecutorService io = Executors.newSingleThreadExecutor();
    private final ScheduledExecutorService watchdog = Executors.newSingleThreadScheduledExecutor();
    private int request;
    private boolean searching;
    private volatile boolean newGame = true, dead;

    Engine(String... command) throws IOException {
        process = new ProcessBuilder(command).redirectErrorStream(true).start();
        in = new BufferedReader(new InputStreamReader(process.getInputStream()));
        out = new OutputStreamWriter(process.getOutputStream());
        try { send("uci"); waitFor("uciok", null, 20000); }
        catch (IOException e) { close(); throw e; }
    }
    private static String quote(String s) { return "'" + s.replace("'", "'\\''") + "'"; }
    // Copies the file as root, then runs it as the shell user (uid 2000), not as root.
    static Engine root(String path) throws Exception {
        String target = "/data/local/tmp/chess_engine_" + Integer.toHexString(path.hashCode());
        String temp = target + "." + System.nanoTime();
        Process copy = new ProcessBuilder("su", "-c", "cp " + quote(path) + " " + temp
                + " && chmod 755 " + temp + " && mv -f " + temp + " " + target).start();
        if (!copy.waitFor(30, TimeUnit.SECONDS) || copy.exitValue() != 0)
            throw new IOException("su copy failed");
        return new Engine("su", "2000", "-c", target);
    }
    boolean alive() { return !dead && process.isAlive(); }
    private synchronized void send(String s) throws IOException { Core.log("engine >", s); out.write(s + "\n"); out.flush(); }

    private void waitFor(String prefix, Reply reply, long timeoutMs) throws IOException {
        ScheduledFuture<?> timer = timeoutMs > 0
                ? watchdog.schedule(() -> { process.destroyForcibly(); }, timeoutMs, TimeUnit.MILLISECONDS) : null;
        try {
            String line;
            while ((line = in.readLine()) != null) {
                if (line.startsWith("option name ")) parseOption(line);
                if (reply != null && line.startsWith("info ") && line.contains(" score ") && line.contains(" pv ")) {
                    String[] t = line.substring(line.indexOf(" score ") + 7).split(" ");
                    reply.score = t.length > 1 ? t[0] + " " + t[1] : "";
                    reply.info = line;
                    reply.line = line.substring(line.indexOf(" pv ") + 4);
                }
                if (!line.startsWith("info ")) Core.log("engine <", line);
                if (line.startsWith(prefix)) {
                    String[] words = line.split(" ");
                    if (reply != null && words.length > 1) reply.best = words[1];
                    return;
                }
            }
            dead = true;
            throw new IOException("engine stopped");
        } finally { if (timer != null) timer.cancel(false); }
    }
    private void parseOption(String line) {
        String[] t = line.substring(12).split(" ");
        Option o = new Option();
        StringBuilder text = new StringBuilder();
        String key = "name";
        for (int i = 0; i <= t.length; i++) {
            boolean keyword = i == t.length || t[i].equals("type") || t[i].equals("default")
                    || t[i].equals("min") || t[i].equals("max") || t[i].equals("var");
            if (!keyword) { if (text.length() > 0) text.append(' '); text.append(t[i]); continue; }
            String v = text.toString();
            text.setLength(0);
            try {
                switch (key) {
                    case "name": o.name = v; break;
                    case "type": o.type = v; break;
                    case "default": o.value = v.equals("<empty>") ? "" : v; break;
                    case "min": o.min = Integer.parseInt(v); break;
                    case "max": o.max = Integer.parseInt(v); break;
                    default: o.vars.add(v);
                }
            } catch (NumberFormatException ignored) { }
            if (i < t.length) key = t[i];
        }
        options.add(o);
    }
    private void sync() throws IOException { send("isready"); waitFor("readyok", null, 20000); }
    private void queue(IoTask task) {
        if (io.isShutdown()) return;
        io.execute(() -> { try { task.run(); } catch (IOException e) { dead = true; } });
    }
    private interface IoTask { void run() throws IOException; }

    // Queued behind a running search, so an option never reaches a searching engine.
    void option(String name, String value) {
        queue(() -> { send("setoption name " + name + (value == null ? "" : " value " + value)); sync(); });
    }
    void newGame() { newGame = true; }
    void raw(String command) { queue(() -> send(command)); }

    void search(String position, String go, long timeoutMs, Done done) {
        final int mine;
        synchronized (this) { mine = ++request; }
        io.execute(() -> {
            Reply reply = new Reply();
            try {
                if (newGame) { newGame = false; send("ucinewgame"); sync(); }
                synchronized (this) {
                    if (mine != request) return;
                    send(position);
                    send("go" + go);
                    searching = true;
                }
                waitFor("bestmove", reply, timeoutMs);
                synchronized (this) { searching = false; }
                done.done(reply, null);
            } catch (IOException e) {
                dead = true;
                done.done(null, e);
            }
        });
    }
    // "Stop" button: the engine still answers with its best move
    synchronized void stopNow() {
        if (searching) try { send("stop"); } catch (IOException ignored) { }
    }
    // the position is gone: drop a queued search, stop a running one
    synchronized void cancel() {
        request++;
        stopNow();
    }
    void close() {
        cancel();
        try { send("quit"); } catch (IOException ignored) { }
        dead = true;
        process.destroy();
        io.shutdown();
        watchdog.shutdownNow();
    }
}
