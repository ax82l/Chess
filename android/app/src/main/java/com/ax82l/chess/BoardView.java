package com.ax82l.chess;
import android.app.AlertDialog;
import android.content.Context;
import android.graphics.*;
import android.view.*;
public class BoardView extends View {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int selected = -1;
    int theme = 0;
    boolean flip = false, showMoves = true, coords = true;
    int light, dark, whitePiece = 0xFFF5F5F5, blackPiece = 0xFF141414, shape = 0;   // 0 normal, 1 letter, 2 blindfold
    java.util.function.IntConsumer editor;
    char[] preview;
    private static final int[][] THEMES = {{0xFF769656, 0xFFEEEED2}, {0xFFB58863, 0xFFF0D9B5}, {0xFF4B7399, 0xFFEAE9D2}, {0xFF555555, 0xFFBBBBBB}};
    void nextTheme() { theme = (theme + 1) % THEMES.length; invalidate(); }
    public BoardView(Context c) { super(c); }
    void clearSelection() { selected = -1; invalidate(); }
    @Override protected void onDraw(Canvas canvas) {
        float cell = Math.min(getWidth(), getHeight()) / 8f;
        String pieces = preview != null ? new String(preview) : Core.pieces();
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTextSize(cell * 0.8f);
        for (int sq = 0; sq < 64; sq++) {
            int file = sq % 8, rank = sq / 8;
            boolean f = flip ^ Core.flipped();
            float x = (f ? 7 - file : file) * cell, y = (f ? rank : 7 - rank) * cell;
            paint.setColor(sq == selected ? 0xFFF6F669 : (file + rank) % 2 == 0 ? (dark != 0 ? dark : THEMES[theme][0]) : (light != 0 ? light : THEMES[theme][1]));
            canvas.drawRect(x, y, x + cell, y + cell, paint);
            if (showMoves && selected >= 0 && Core.targets(selected).matches(".*," + sq + "p?,.*")) {
                paint.setColor(0x66000000);
                canvas.drawCircle(x + cell / 2, y + cell / 2, cell * 0.16f, paint);
            }
            if (coords) {
                paint.setColor(0xAA000000);
                paint.setTextSize(cell * 0.18f);
                if (file == (f ? 7 : 0)) canvas.drawText("" + (rank + 1), x + cell * 0.12f, y + cell * 0.22f, paint);
                if (rank == (f ? 7 : 0)) canvas.drawText("" + (char) ('a' + file), x + cell * 0.88f, y + cell * 0.95f, paint);
                paint.setTextSize(cell * 0.8f);
            }
            char p = pieces.charAt(sq);
            if (shape == 2) continue;
            if (p == '.') continue;
            boolean white = Character.isUpperCase(p);
            int i = "KQRBNP".indexOf(Character.toUpperCase(p));
            paint.setColor(white ? whitePiece : blackPiece);
            paint.setShadowLayer(3, 0, 0, white ? 0xFF000000 : 0xFFFFFFFF);
            canvas.drawText(shape == 1 ? "" + Character.toUpperCase(p) : "\u265A\u265B\u265C\u265D\u265E\u265F".charAt(i) + "\uFE0E",
                    x + cell / 2, y + cell * 0.8f, paint);
            paint.clearShadowLayer();
        }
    }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (e.getAction() != MotionEvent.ACTION_DOWN) return true;
        float cell = Math.min(getWidth(), getHeight()) / 8f;
        int file = (int) (e.getX() / cell), row = (int) (e.getY() / cell);
        if (file > 7 || row > 7) return true;
        boolean f = flip ^ Core.flipped();
        int sq = (f ? row : 7 - row) * 8 + (f ? 7 - file : file);
        if (editor != null) { editor.accept(sq); invalidate(); return true; }
        String targets = selected >= 0 ? Core.targets(selected) : ",";
        if (targets.contains("," + sq + "p,")) {
            final int from = selected;
            // values follow PieceType: queen 5, rook 4, bishop 3, knight 2
            new AlertDialog.Builder(getContext()).setItems(new String[]{"وزير", "رخ", "فيل", "حصان"},
                    (d, which) -> { Core.move(from, sq, 5 - which); invalidate(); }).show();
            selected = -1;
        } else if (targets.contains("," + sq + ",")) {
            Core.move(selected, sq, 0);
            selected = -1;
        } else selected = Core.pieces().charAt(sq) == '.' ? -1 : sq;
        invalidate();
        return true;
    }
}
