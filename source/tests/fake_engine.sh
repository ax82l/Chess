#!/bin/sh
# fake_engine.sh
# Chess — Terminal Chess Platform
# Copyright (C) 2026 ax82l
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License as published by
# the Free Software Foundation, either version 3 of the License, or
# (at your option) any later version.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <https://www.gnu.org/licenses/>.

mode="${FAKE_ENGINE_MODE:-normal}"
log="${FAKE_ENGINE_LOG:-/dev/null}"
best="${FAKE_BESTMOVE:-e2e4}"
seq="${FAKE_SEQ:-a2a3 b2b3 c2c3 d2d3}"
gocount=0
echo "noise on stderr" >&2
while IFS= read -r line; do
  echo "$line" >> "$log"
  case "$line" in
    uci)
      fds=$(ls /proc/self/fd | wc -l)
      err=$(readlink /proc/self/fd/2)
      echo "id name FakeEngine fds=$fds err=$err"
      echo "id author tests"
      echo "option name Hash type spin default 16 min 1 max 1024"
      echo "option name Clear Hash type button"
      echo "uciok"
      if [ "$mode" = "crash_after_uci" ]; then exit 0; fi
      ;;
    isready)
      echo "readyok"
      ;;
    go*)
      gocount=$((gocount + 1))
      case "$mode" in
        hang) ;;
        crash_on_go) exit 0 ;;
        illegal) echo "bestmove a1a1" ;;
        none) echo "bestmove (none)" ;;
        delayed)
          sleep 0.3
          echo "info depth 1 score cp 10"
          echo "bestmove $(echo "$seq" | cut -d' ' -f$gocount)"
          ;;
        infoheavy)
          echo "info depth 5 seldepth 7 multipv 1 score cp 20 wdl 400 300 300 nodes 1000 nps 5000 currmove e2e4 currmovenumber 1 hashfull 12 time 15 pv e2e4 e7e5"
          echo "info depth 4 multipv 2 score cp -5 nodes 7 pv d2d4"
          echo "bestmove $best"
          ;;
        *)
          echo "info depth 3 score cp 25 nodes 100 time 5 pv $best"
          echo "bestmove $best"
          ;;
      esac
      ;;
    quit)
      exit 0
      ;;
  esac
done
