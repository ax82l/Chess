package com.ax82l.chess;
final class Core {
    static { System.loadLibrary("chessbridge"); }
    static native void start(int minutes, int increment);
    static native String loadFen(String fen);
    static native String pieces();
    static native String targets(int from);
    static native boolean move(int from, int to, int promotion);
    static native void undo();
    static native String status();
    static native String pgn();
    static native String fen();
    static native void openPuzzles(String dir, String seed);
    static native boolean nextPuzzle();
    static native void hint();
    static native void reveal();
    static native boolean flipped();
    static native void devMode(boolean on, String logPath);
    static native void log(String tag, String text);
    static native String devInfo();
    static native String save();
    static native void redo();
    static native void blackTime(int minutes, int increment);
    static native String presets();
    static native String text_lines(boolean help);
    static native String stats();
    static native void load(String data);
    static native boolean text(String move);
    static native void rules(boolean threefold, boolean fiftyMove);
    static native String themes();
    static native void setFilter(int theme, int difficulty);
    static native void generate(boolean on);
}
