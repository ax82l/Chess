// BoardView.java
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
import android.content.Context;
import android.graphics.*;
import android.view.*;

// Only draws what it is given; the activity decides what a tap means.
public class BoardView extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    int theme = 0;
    boolean flip = false, coords = true;
    int light, dark, whitePiece = 0xFFF5F5F5, blackPiece = 0xFF141414, shape = 0;   // 0 normal, 1 letter, 2 blindfold
    String pieces = "................................................................";
    final boolean[] dots = new boolean[64];
    int selected = -1, lastFrom = -1, lastTo = -1, check = -1, hintFrom = -1, hintTo = -1;
    java.util.function.IntConsumer onSquare;
    private static final int[][] THEMES = {{0xFF769656, 0xFFEEEED2}, {0xFFB58863, 0xFFF0D9B5}, {0xFF4B7399, 0xFFEAE9D2}, {0xFF555555, 0xFFBBBBBB}};

    void nextTheme() { theme = (theme + 1) % THEMES.length; invalidate(); }
    public BoardView(Context c) { super(c); }

    @Override protected void onMeasure(int widthSpec, int heightSpec) {
        int side = MeasureSpec.getSize(widthSpec);
        int limit = (int) (getResources().getDisplayMetrics().heightPixels * 0.62f);
        side = Math.min(side, limit);
        setMeasuredDimension(side, side);
    }
    @Override protected void onDraw(Canvas canvas) {
        float cell = Math.min(getWidth(), getHeight()) / 8f;
        paint.setTextAlign(Paint.Align.CENTER);
        for (int sq = 0; sq < 64; sq++) {
            int file = sq % 8, rank = sq / 8;
            float x = (flip ? 7 - file : file) * cell, y = (flip ? rank : 7 - rank) * cell;
            paint.setColor((file + rank) % 2 == 0 ? (dark != 0 ? dark : THEMES[theme][0]) : (light != 0 ? light : THEMES[theme][1]));
            canvas.drawRect(x, y, x + cell, y + cell, paint);
            int tint = sq == selected ? 0xCCF6F669 : sq == check ? 0xAAE53935 : sq == hintFrom || sq == hintTo ? 0xAA29B6F6
                    : sq == lastFrom || sq == lastTo ? 0x66CDDC39 : 0;
            if (tint != 0) { paint.setColor(tint); canvas.drawRect(x, y, x + cell, y + cell, paint); }
            if (dots[sq]) {
                paint.setColor(0x66000000);
                canvas.drawCircle(x + cell / 2, y + cell / 2, cell * 0.16f, paint);
            }
            if (coords) {
                paint.setColor(0xAA000000);
                paint.setTextSize(cell * 0.18f);
                if (file == (flip ? 7 : 0)) canvas.drawText("" + (rank + 1), x + cell * 0.12f, y + cell * 0.22f, paint);
                if (rank == (flip ? 7 : 0)) canvas.drawText("" + (char) ('a' + file), x + cell * 0.88f, y + cell * 0.95f, paint);
            }
            char p = pieces.charAt(sq);
            if (shape == 2 || p == '.') continue;
            boolean white = Character.isUpperCase(p);
            int i = "KQRBNP".indexOf(Character.toUpperCase(p));
            paint.setTextSize(cell * 0.8f);
            paint.setColor(white ? whitePiece : blackPiece);
            paint.setShadowLayer(3, 0, 0, white ? 0xFF000000 : 0xFFFFFFFF);
            canvas.drawText(shape == 1 ? "" + Character.toUpperCase(p) : "\u265A\u265B\u265C\u265D\u265E\u265F".charAt(i) + "\uFE0E",
                    x + cell / 2, y + cell * 0.8f, paint);
            paint.clearShadowLayer();
        }
    }
    // act on release, so scrolling the page across the board does nothing
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (e.getAction() == MotionEvent.ACTION_UP) {
            float cell = Math.min(getWidth(), getHeight()) / 8f;
            int file = (int) (e.getX() / cell), row = (int) (e.getY() / cell);
            if (e.getX() >= 0 && e.getY() >= 0 && file < 8 && row < 8 && onSquare != null)
                onSquare.accept((flip ? row : 7 - row) * 8 + (flip ? 7 - file : file));
            performClick();
        }
        return true;
    }
    @Override public boolean performClick() { super.performClick(); return true; }
}
