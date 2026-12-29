# Asuka OS 3.9.19 (`os3_v51`) 验证记录

- **固件路径**：`assets/Asuka-OS3-OS3919-SAFE-SLOT.bin`
- **大小**：`8,194,312` bytes（`64,019` 个 128B OTA 包）
- **SHA-256**：`4f60c7dc55ab4ab3fe750a5320a0ef6d5665047130153355e0c4279fbf049441`
- **MD5**：`6a6bf286e8507c9ad75b7dad57d7b9a1`
- **IAP CRC**：`0xc1bd90cb`（App checkCode `77331845`）
- **模块占用**：`111,814` bytes（剩余空间 `19,002` bytes；`.text 85,550` / `.data 7,056` / `.bss 19,208`）
- **基线**：OS3.9.18 SAFE-SLOT，只替换自定义模块；原厂 1945 OS、hook、`/data/asuka/asuka_os26.rfs` 资源分区与 3.9.18 逐字节相同
- **配套手机端**：`Ninebot_4.3` v1.2.2 / Android 0.1.8（协议无变化）
- **发布状态**：`vehicle_release: false`（模拟器与主机单元测试已通过，待实车验证）

## 核心改动（相对 OS3.9.18）

3.9.18 把主题背景和开机动画改成 VE 非缓存解码（`ve_bind(..., cache=0)`）：每换一帧都要先申请一块 480×272×3 ≈ 383 KB 的连续 CMA。申请不到时只会“保留上一帧、退避重试”，而 HUD 的 PNG 仍然占在 LVGL 图片缓存里不会被淘汰，于是画面永久停住。OS3.1 V1 走 LVGL 缓存路径，内存紧张时缓存会自动淘汰旧图，所以同样的主题不会卡。

1. **解码器持续缺内存判定（`ve_surface.h`）**
   - 新增 `ve_starving()`：连续 `VE_STARVE_FAILS = 4` 次因 CMA 不足或解码失败而保持上一帧（约 220 ms 退避）时返回真；任意一次成功提交即清零。
2. **主题背景回退到 LVGL 缓存路径（`theme_engine.h`）**
   - `anim_full` / 非瓦片复用 `anim_roi` 在 `ve_starving()` 时：`ve_detach` 释放双缓冲解码面，改用 `lv_image_set_src` 按帧播放（与 OS3.1 V1 相同，由 LVGL LRU 统一管理内存）。
   - 回退状态在本次主题加载期间保持（开机动画结束、页面切回时不再重新卡 220 ms），主题卸载/切槽后重置。
   - 内存充足的主题仍走 3.9.18 的 VE 直通路径，行为不变。
3. **主题开机动画不再停在首帧（`custom_boot.h`）**
   - 开始播放主题开机动画前调用 `lv_image_cache_drop(NULL)`：此时仪表界面被幕布盖住，先把 HUD 已解码的 PNG 还给 CMA，确保两块 480×272 开机帧放得下。
   - 播放中 `ve_starving()` 时同样 `ve_detach` 并切换到 LVGL 缓存路径继续播放，不再整段停留在第 0 帧（KTM 等主题第 0 帧为纯黑，表现为“开机动画不显示”）。
4. **星环银色光弧坐标（`os2_v35/tiles.h`）**
   - 3.9.19 自带 `os2_v35` 头文件目录。`tile_xy` 的 `R_silver0..7`（`hud068`–`hud075`）取自 3.9.18 发布二进制；`V38/os2_v35` 是更早的快照，直接用它编译会让星环银色光弧向内偏移约 8 px。其余表（`arc_xy`、`v_stem_pool`、`v_runs`）与 3.9.18 二进制逐字节一致。

## 电脑端验证结果

- 构建：Homebrew LLVM `22.1.8` clang + conda-forge `ld.lld`，RV32IMAC，`-Oz -msave-restore`（与 3.9.18 相同参数）；`__riscv_save_*/__riscv_restore_*` 与 `__ashldi3/__lshrdi3` 由 `mac_splice/` 提供，替代 ESP `libgcc.a`。
- 打包链路自检：OS3.9.18 解密后重新加密，与原文件逐字节一致。
- 编译环境自检：未修改的 3.9.18 源码在本机编译后，star_voyage 背景卡住现象与官方 3.9.18 完全一致。
- 模拟器（`ninebot-43-emulator`，底包 `tft_1945_电摩4.3_7.9.9_original.bin`）：
  - `star_voyage_8bit_43.nbtheme`（anim_full 60 帧 + 大 HUD）功率/档位/车速连续变化 9 秒后：3.9.18 背景 1.5 s 内变化 `0` 像素（卡住），3.9.19 变化 `9,377 / 10,015` 像素（正常播放）。
  - 模拟真车开机内存紧张（测试版抬高连续 CMA 门槛）：3.9.18 整个开机过程屏幕不刷新；3.9.19 KTM 修复版与 star_voyage 的开机动画完整播放后进入仪表。
  - 回归：星环 15 种状态（侧边菜单、本次骑行、E/D/S/X2 档、能量回收、灯光、换挡、低电高温、驻车、内置开机动画）及 7 个自定义主题（KTM 修复版、CP2077、Audi、BMW、EVA、MIUI、Polestar），与 3.9.18 截图逐像素一致。
- 主机 C 单元测试 **19/21 PASS**：`ve_test` 新增持续缺内存判定用例。`os35_stage2_test`、`os36_stage3_test` 在未修改的 3.9.18 源码上同样失败（GE2D stage2 mock 与当前实现不符），与本次改动无关。

![star_voyage 背景对比](verification/star_voyage_bg_3918_vs_3919.png)

![内存紧张时的 KTM 开机动画](verification/ktm_boot_under_cma_pressure_3919.png)

## 在 macOS 上重建

```bash
cd firmware/OS3.9.19/mac_splice
LLVM_BIN=/usr/local/opt/llvm/bin LLD=/path/to/ld.lld \
EMULATOR=/path/to/ninebot-43-emulator ./rebuild.sh
```

`rebuild.sh` 编译 `os3_v51/frontend.c`，把模块替换进 `assets/Asuka-OS3-OS3918-SAFE-SLOT.bin` 并重新打包为 `assets/Asuka-OS3-OS3919-SAFE-SLOT.bin`；相同工具链下输出可逐字节复现。Windows 完整流水线见 `build_os3_v51.py` / `compile_os3_v51.py`（沿用 3.9.18 kit 结构）。
