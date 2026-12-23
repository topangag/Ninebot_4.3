# Asuka OS 3.9.18 (`os3_v50`) 验证记录

- **固件路径**：`local-versions\firmware\asuka-os3\OS3.9.18\Asuka-OS3-OS3918-SAFE-SLOT.bin`
- **大小**：`8,193,928` bytes（`64,016` 个 128B OTA 包）
- **SHA-256**：`30453858744a5effe70127cc75fe5f47189c98140432efddf7dc206e85758658`
- **MD5**：`0e7504f02a03896ef3a0324b2bfef6fe`
- **IAP CRC**：`0xc1b850c2`
- **模块占用**：`111,529` bytes（剩余空间 `19,287` bytes；`.text 85,273` / `.data 7,016` / `.bss 19,240`）
- **配套手机端**：`Ninebot_4.3` v1.2.1（Build `68`）
- **发布状态**：`vehicle_release: false`（已完成电脑端编译器、打包与主机单元测试验证，待实车联调验证）

## 核心改动（相对 OS3.9.17）

1. **实时专辑封面接收通道（`OS39_PKT_COVER = 7`，UDP 16871）**
   - `os39_meta.h` 新增 `51×51` RGB565 LE 静态 BSS 封面缓冲（`5,202` 字节，零 CMA 内存分配），支持 6 分片重组（每片 `867` 字节）、`track_id` 校验与切歌/停播/断链自动清零。
   - `voltage.h` 将 UDP 16871 接收缓冲从 `192` 字节扩展至 `1024` 字节，单次轮询最多收 `12` 个数据报，支持单次突发接收完整 6 片封面包。
   - `hud.h` 新增静态 `LvImgDsc g_cov_dsc`（`0x00001219u`，`51×51`，`stride=102`），当 `cover_gen` 更新时自动从默认封面 `r_cov_def.png` 切换为实时专辑封面；切歌/停播/断链时自动回退默认封面，并在 0 km/h 静止状态下也会通过 `meta_was_dirty` 立即触发刷新。
2. **低带宽省 Wi-Fi 传输策略适配**
   - 音乐元数据通道超时 `OS39_MUSIC_TTL_MS` 调整为 `15,000 ms`（导航保持 `3,000 ms`），配合手机端“切歌/切状态/拖拽进度（≥4 秒）才发音乐包 + 10 秒静音保活 + 每首歌仅发一次封面”的策略，避免高频重复传图占用 CarPlay 视频流 Wi-Fi 带宽；播放进度由仪表端 `os39_meta_tick()` 按 1 Hz 本地推算。
   - 保持 Phase 1 安全基线（GE2D Normal-Mode MMIO 保持冻结，不触碰出厂 `default.rfs` / BLE / 字体 / Bootloader）。

## 电脑端验证结果

- Clang `23.1.6` RV32IMAC 交叉编译：`BUILD_SUCCESS`（`headroom=[25727, 24981]`）。
- 主机 C 单元测试 **6/6 PASS**：
  - `os3_hw_test`: PASS
  - `os39_router_test`: PASS
  - `os38_owner_test`: PASS
  - `projection_guard_test`: PASS
  - `os34_stage1_test`: PASS
  - `os39_meta_test`: PASS（含 `cover51x51` 6 分片重组、旧 `track_id` 拦截、切歌清零及 15s 音乐 TTL 检查）
