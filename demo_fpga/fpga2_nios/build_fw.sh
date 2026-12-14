#!/usr/bin/env bash
# Build firmware Nios V ra app.elf.
# Công cụ Nios V không nhận đường dẫn có dấu cách, nên build tại E:/nios_build/fpga2.
# Nguồn gốc vẫn ở thư mục dự án: mỗi lần chạy, script chép lại firmware/*.c,*.h và nios_sys.sopcinfo sang,
# vì vậy chỉ sửa code trong dự án, không sửa bản chép ở E:/nios_build.
# Chạy (Git Bash): bash build_fw.sh      -> E:/nios_build/fpga2/app/build/app.elf
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT=/e/nios_build/fpga2
Q=/d/APP/Quartus/24.1std
export PATH="$Q/niosv/bin:$Q/riscfree/toolchain/riscv32-unknown-elf/bin:$Q/riscfree/build_tools/cmake/bin:$Q/riscfree/build_tools/bin:$PATH"

# 1. Chép nguồn (bỏ thư mục test: chỉ chạy trên PC bằng gcc)
mkdir -p "$OUT/src"
rm -f "$OUT"/src/*
cp "$HERE"/firmware/*.c "$HERE"/firmware/*.h "$OUT/src/"
cp "$HERE/quartus/nios_sys.sopcinfo" "$OUT/"

# 2. BSP (HAL) chỉ tạo khi chưa có hoặc hệ phần cứng mới hơn
if [ ! -f "$OUT/bsp/settings.bsp" ] || [ "$OUT/nios_sys.sopcinfo" -nt "$OUT/bsp/settings.bsp" ] || [ "$0" -nt "$OUT/bsp/settings.bsp" ]; then
  rm -rf "$OUT/bsp"
  # Thư viện C nhỏ (picolibc, Nios V không có tùy chọn small_c_library như Nios II) + driver gọn, tắt exit/C++:
  # bản newlib đầy đủ (do snprintf) làm code ~110 KB, không vừa RAM 64 KiB.
  niosv-bsp.exe -c -t=hal -s="E:/nios_build/fpga2/nios_sys.sopcinfo" \
    --cmd="set_setting hal.linker.use_picolibc true" \
    --cmd="set_setting hal.enable_reduced_device_drivers true" \
    --cmd="set_setting hal.enable_exit false" \
    --cmd="set_setting hal.enable_c_plus_plus false" \
    "E:/nios_build/fpga2/bsp/settings.bsp"
fi

# 3. Project ứng dụng (CMakeLists) rồi build
rm -rf "$OUT/app"
niosv-app.exe -a="E:/nios_build/fpga2/app" -b="E:/nios_build/fpga2/bsp" -s="E:/nios_build/fpga2/src" -e=app.elf
# Release = -O2: bản Debug mặc định là -O0, mọi biến đi qua stack, vòng lặp chậm hơn vài lần (rv32i không có lệnh chia).
cmake.exe -S "E:/nios_build/fpga2/app" -B "E:/nios_build/fpga2/app/build" -G "Unix Makefiles" -DCMAKE_MAKE_PROGRAM=make.exe -DCMAKE_BUILD_TYPE=Release
make.exe -C "E:/nios_build/fpga2/app/build"
riscv32-unknown-elf-size "E:/nios_build/fpga2/app/build/app.elf"
