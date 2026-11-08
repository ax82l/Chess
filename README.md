# Chess — Terminal Chess Platform

Copyright (C) 2026 ax82l

## License

This program is free software, licensed under the **GNU General Public License, version 3 or (at your option) any later version**.

You are free to use, study, modify and share it, as long as:

- the copyright notice (`Copyright (C) 2026 ax82l`) and the license text are kept with every copy or substantial portion of the code, and
- any modified version you distribute is released under the same license, with its source code available.

The full license text is in the [LICENSE](LICENSE) file. The program also shows it from the menu: About → View Full License.

This program comes with ABSOLUTELY NO WARRANTY.

## Developer mode (debug panel and logs)

Off by default. Turn it on inside the program with `/debug` (and `/loglevel`, `/log`), or start with:

```
chess_tui --debug                  # side panel + log at level info
chess_tui --log-level=trace        # log every engine line, no panel
chess_tui --log-file=/tmp/chess.log
```

The log is written to `~/.chess_by_ax82l_debug.log` (rotated to `.log.1` at 1 MB). See the changelog for what is recorded at each level.
