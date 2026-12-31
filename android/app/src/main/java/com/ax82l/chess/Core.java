// Core.java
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
final class Core {
    static { System.loadLibrary("chessbridge"); }
    static native void useReview(boolean on);
    static native void start(int minutes, int increment, String fen);
    static native String check(String fen);
    static native String loadFen(String fen);
    static native String placementOf(String fen);
    static native String pieces();
    static native int[] moves();
    static native int[] marks();
    static native long revision();
    static native boolean whiteToMove();
    static native boolean move(int from, int to, int promotion);
    static native void undo();
    static native void redo();
    static native void undoFor(boolean white);
    static native void redoFor(boolean white);
    static native boolean canUndo();
    static native boolean canRedo();
    static native void resign(boolean white);
    static native void draw();
    static native void pause();
    static native void resume();
    static native String result();
    static native String status();
    static native String clockOf(boolean white);
    static native String enginePosition();
    static native String clockArgs();
    static native String pgn();
    static native String fen();
    static native void blackTime(int minutes, int increment);
    static native String presets();
    static native String about();
    static native String stats();
    static native String save();
    static native void load(String data);
    static native boolean text(String move);
    static native void rules(boolean threefold, boolean fiftyMove);
    static native String themes();
    static native void setFilter(int theme, int difficulty);
    static native void generate(boolean on);
    static native void openPuzzles(String dir, String seed);
    static native boolean puzzlesReady();
    static native boolean nextPuzzle();
    static native void leavePuzzles();
    static native int puzzleState();
    static native void hint();
    static native void reveal();
    static native boolean flipped();
    static native void devMode(boolean on, String logPath);
    static native void log(String tag, String text);
    static native String devInfo();
}
