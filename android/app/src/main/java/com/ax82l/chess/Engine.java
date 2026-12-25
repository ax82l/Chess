package com.ax82l.chess;
import java.io.*;
import java.util.concurrent.*;
final class Engine {
    static final class Reply { String best, score = "", line = "", info = ""; }
    private final Process process;
    private final BufferedReader in;
    private final Writer out;
    private final ScheduledExecutorService watchdog = Executors.newSingleThreadScheduledExecutor();

    Engine(String... command) throws IOException {
        process = new ProcessBuilder(command).redirectErrorStream(true).start();
        in = new BufferedReader(new InputStreamReader(process.getInputStream()));
        out = new OutputStreamWriter(process.getOutputStream());
        try { send("uci"); waitFor("uciok", null); }
        catch (IOException e) { close(); throw e; }
    }
    private static String quote(String s) { return "'" + s.replace("'", "'\\''") + "'"; }
    // Copies the file as root, then runs it as the shell user (uid 2000), not as root.
    static Engine root(String path) throws Exception {
        String target = "/data/local/tmp/chess_engine";
        Process copy = new ProcessBuilder("su", "-c",
                "cp " + quote(path) + " " + target + " && chmod 755 " + target).start();
        if (!copy.waitFor(30, TimeUnit.SECONDS) || copy.exitValue() != 0)
            throw new IOException("su copy failed");
        return new Engine("su", "2000", "-c", target);
    }
    private synchronized void send(String s) throws IOException { Core.log("engine >", s); out.write(s + "\n"); out.flush(); }
    private void waitFor(String prefix, Reply reply) throws IOException {
        ScheduledFuture<?> timer = watchdog.schedule(() -> process.destroyForcibly(), 20, TimeUnit.SECONDS);
        try {
            String line;
            while ((line = in.readLine()) != null) {
                if (reply != null && line.startsWith("info ") && line.contains(" score ") && line.contains(" pv ")) {
                    String[] t = line.substring(line.indexOf(" score ") + 7).split(" ");
                    reply.score = t[0] + " " + t[1];
                    reply.info = line;
                    reply.line = line.substring(line.indexOf(" pv ") + 4);
                }
                if (!line.startsWith("info ")) Core.log("engine <", line);
                if (line.startsWith(prefix)) {
                    if (reply != null) reply.best = line.split(" ")[1];
                    return;
                }
            }
            throw new IOException("engine stopped");
        } finally { timer.cancel(false); }
    }
    void option(String name, int value) throws IOException { send("setoption name " + name + " value " + value); }
    volatile int depth;
    void stop() { try { send("stop"); } catch (IOException ignored) { } }
    void raw(String command) throws IOException { send(command); }
    Reply search(String fen, int millis) throws IOException {
        Reply r = new Reply();
        send("position fen " + fen);
        send("go movetime " + millis + (depth > 0 ? " depth " + depth : ""));
        waitFor("bestmove", r);
        return r;
    }
    void close() { process.destroy(); watchdog.shutdownNow(); }
}
