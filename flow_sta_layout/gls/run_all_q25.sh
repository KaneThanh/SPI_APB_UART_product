#!/bin/bash
# 3 corner x (20 public + 108 hidden), tuần tự, public trước. Chạy lại lệnh này để tiếp tục sau khi bị ngắt.
cd "$(dirname "$0")"; mkdir -p run_q25
for s in public hidden; do for c in tt ss ff; do
  bash run_q25.sh $c $s 1 > run_q25/${c}_$s.log 2>&1
  echo "$c $s: $(tail -1 run_q25/${c}_$s.log)"; grep -E ' FAIL ' run_q25/${c}_$s.log | head -8
done; done
echo DONE
