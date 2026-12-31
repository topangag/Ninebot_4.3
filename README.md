# Ninebot_4.3

> **[iOS 1.2.7（Build 74）与 Asuka OS4.1 V146 预发布版](https://github.com/topangag/Ninebot_4.3/releases/tag/1.2.7)** · 九号 4.3 英寸仪表，原厂 1945 基线。仅供停车复测，尚未完成实车及官方 App 兼容性验证。
>
> [Android 0.1.8](https://github.com/topangag/Ninebot_4.3/releases/tag/android-v0.1.8) 同步对齐 iOS 1.2.2 与 Asuka OS 3.9.18：新增导航与音乐双卡片（含实时专辑封面）、自定义主题槽位选择（A/B/C）及仪表日志 CSV 导出。
>
> [OS 3.9.18 固件源码和验证说明](firmware/OS3.9.18/) · [V38 历史源码](firmware/V38/) · [自定义主题设计 Skill](skills/nbtheme-creator-pack/SKILL.md) · [下载 Skill ZIP](https://github.com/topangag/Ninebot_4.3/releases/download/1.0.14/nbtheme-creator-pack.zip)

面向九号 4.3 英寸仪表的手机配套应用与定制固件完整源码，包含 **iOS（iPhone）版**、**Android（安卓）版** 与 **Asuka OS 仪表固件源码**，提供 CarPlay / CarLife 投屏、导航与音乐双卡片（含实时专辑封面）、车辆蓝牙配对以及 **TFT 固件刷写（OTA）工具模块**。

- **iOS / iPhone 版**　[下载 1.2.7 未签名 IPA](https://github.com/topangag/Ninebot_4.3/releases/download/1.2.7/Ninebot_4.3-1.2.7-unsigned.ipa) · [应用源码](App/) · [核心源码](Sources/)。需自行签名。原版 IPA 内含可提取的共享配件身份材料。
- **仪表固件**　[下载 OS4.1 V146 停车测试版](assets/Asuka-OS4-OS41-V146-SAFE-SLOT.bin) · [源码及验证结果](firmware/OS4.1-V146/) · [历史版本 OS 3.9.18](assets/Asuka-OS3-OS3918-SAFE-SLOT.bin)
- **Android / 安卓版**：位于 [`android/`](android/) 目录，最新版 Release 标签为 `android-v0.1.8`（`.apk`）

## 版本更新

### [Asuka OS 4.1 V146 · iOS 1.2.7（Build 74）](https://github.com/topangag/Ninebot_4.3/releases/tag/1.2.7) · 停车测试版

**仪表固件 · V146**

- **开机动画**　MiOS 逐帧释放解码内存。若持续解码失败，仪表会跳过动画，避免误播 Asuka 标志。
- **壁纸导入**　修复从 MiOS 首次向空槽位导入自定义壁纸时可能失败的问题。
- **档位提示**　MiOS 新增绿色 **H 驻坡**，倒车时优先显示橙色 **R 倒车**。
- **切页与主页**　标准转场从 254 ms 缩短至 198 ms，快速转场从 174 ms 缩短至 144 ms。调整主页降频策略，减少偶发慢帧对后续动画的影响。

**iPhone 应用 · 1.2.7**

- **壁纸市场**　可以从市场下载壁纸，也可以导入本地 `.nbtheme` 文件，选择 A、B、C 中的目标槽位后推送到仪表。

**验证进度**　[80 项主机测试全部通过](firmware/OS4.1-V146/v146_host.json)，QEMU 完成 36 帧开机动画绑定。实车切页响应、主页帧率、驻坡信号及官方九号 App 兼容性仍待确认。[查看验证记录和截图](firmware/OS4.1-V146/)

<details>
<summary>历史更新 · Asuka OS 3.9.18 与 iOS 1.2.2（相对 OS 3.1 V1）</summary>

- **新增导航与音乐双卡片（含实时专辑封面）**：通过 UDP `16871`（`N3MD` v1）将 iPhone 实时导航指令与音乐信息推送至仪表星环主页；支持通过 iAP2 NowPlaying（参数 ID `20`）与 File Transfer Session 2 传输每首歌的 `51×51` 圆角 RGB565 专辑封面（`OS39_PKT_COVER`），采用**静态 BSS 缓冲零 CMA 占用**。
- **低带宽省 Wi-Fi 传输策略**：同一首歌仅发送一次封面（分两批共 5.2 KB），屏蔽每秒播放进度重发，仅在切歌、播放/暂停状态变化、时长变化或拖拽进度（≥4 秒）时立即发送；采用 10 秒静音保活（仪表端 15 秒 TTL + 本地 1 Hz 推算进度），不挤占 CarPlay 视频流带宽。
- **原生中文字体与左侧菜单观感优化**：导航路名、歌名与歌手名改用仪表原生 `MiSans_Demibold` FreeType 渲染并支持 `LV_LABEL_LONG_DOT` 省略号截断；柔和化左侧快捷菜单红色光晕范围与亮度。
- **修复投屏切回主页空白**：修复 CarPlay 启动或退出切回主页时星环与壁纸偶发空白的问题，退场时延后解码 `ring.jpg` 并在切换完成后主动刷新。
- **消除内置菜单闪屏并优化分页面资源调度**：缓存菜单行布局、进入内置菜单等页面（`page >= 4`）时主动释放 `ring.jpg` 缓存（261 KB CMA），并按页面调整刷新频率以降低 CPU/内存抖动。
- **自定义主题隔离优化**：导入自定义主题壁纸时隐藏原厂 P 档徽标并彻底隔离星环 HUD 元素，避免星环组件串入自定义壁纸。

</details>

**MuoM1ng** · [抖音主页](https://www.douyin.com/user/MS4wLjABAAAA6FPt66V9QtKKYDpyu9GQuFowq9ngsZvLzkcKiFVJwFHjlJFLAc7USgD0J9qf-D7Y?from_tab_name=main)

> **说明**：本仓库包含完整的刷固件功能源码（iOS：`NinebotTftOtaClient`、`NinebotTftOtaViewController`、`NinebotTftOtaSessionLogger`、`N3Container.c`、`ikcp.c`/`ikcp.h`；Android：`android/Ninebot_4.3_Android`）与 Asuka OS 3.9.18 固件源码（`firmware/OS3.9.18/`）。

## 在 iPhone 上构建

在安装 Xcode 26 和 XcodeGen 的 Mac 上，从仓库根目录运行：

```sh
xcodegen generate
open Ninebot_4.3.xcodeproj
```

在 Signing & Capabilities 选择自己的开发团队和可用的 Bundle ID，确认启用 Access WiFi Information。连接 iPhone（iOS 16 或更新版本）并运行应用。

## 刷写固件须知

固件位于仓库/assets目录下，较小的文件为定制（ASUKA）与恢复（Stock）固件包，可配合手机软件进行刷写，大小较大的为原版全量固件包（不建议刷写！里面包含BL和BLE的底层，有风险，作者没试过刷写原版固件包！）
历史版本的实测结果仅适用于当时的车型和版本。刷写前请核对目标、版本及恢复条件。

## 支持状态

### 车型适配情况（九号 4.3 英寸全彩屏）

> 状态说明：`✅` 已实车验证 ·  `⚠️` 部分适配 / 待复测 · `⏳` 待实车验证（欢迎提交实车测试反馈）

| 车型 | 安卓 (Android) | iOS |
| :--- | :--- | :--- |
| **N3 85 2026** | ✅ 已实车验证 | ✅ 已实测（CarPlay 投屏、定制固件刷写与原厂还原） |
| **N3 70 2026** | ✅ 已实车验证 | ✅ 已实车验证 |
| **Mz1 / Mz1 30** | ✅ 已实车验证 | ✅ 已实车验证 |
| **N1 70 / N1 85（含联名款）** | ✅ 已实车验证 | ✅ 已实车验证 |
| **M1 100（含闪骑版）** | ✅ 已实车验证 | ✅ 已实车验证 |
| **Q3 70** | `✅` 已实车验证 | `✅` 已实车验证 |
| **Qz1 60** | ⏳ 待实车验证 | ⏳ 待实车验证 |
| **Qz3 30** | ⏳ 待实车验证 | ⏳ 待实车验证 |
| **QL 系列（QL 家庭版 / QL 85 / QL 85c）** | ⏳ 待实车验证 | ⏳ 待实车验证 |
| **V70** | `✅` 已实车验证 | `✅` 已实车验证 |
| **A2 60 / A2 90（含联名款）** | ✅ 已实车验证 | ✅ 已实车验证 |
| **M95C（改装 4.3 寸彩屏）** | ⏳ 待实车验证 | ⚠️ 已有社区固件，待补全投屏验证 |

> 注：以上仅收录 4.3 英寸彩屏车型，5 英寸屏车型（如 `Mz3 30`、`Fz5 110`、`Fz2 90`、`M95c+ MK2`、`M3 95c MAX` 等）不在本仓库适配范围内。

## 自定义主题仓库（nbtheme-replicas）

| 项目 | 说明 |
| :--- | :--- |
| **用途** | 存放适配 Asuka V38「自定义主题」的 `.nbtheme` 主题包 |
| **适用固件** | Asuka OS2 V38、OS3 V16 及以上固件（480×272）。`.nbtheme` 只替换仪表上的 `/data/themes/active.rfs`，不会刷写固件 |
| **使用方式** | 手机 App 首页「自定义主题壁纸」→ 导入 `.nbtheme` → 连接仪表 Wi-Fi 推送；在仪表「设置 → 主题壁纸 → 壁纸模式」中选择 `CUSTOM THEME` |
| **开机动画** | 主题包现已支持自定义开机动画。|
| **目录结构** | `nbtheme-replicas/<主题>/`：`.nbtheme` 主题包与界面截图 |



| 主题                 | 说明                                                                                                        | 界面截图                                                            | 主题文件                                                                                  |
| :----------------- | :-------------------------------------------------------------------------------------------------------- | :-------------------------------------------------------------: | :------------------------------------------------------------------------------------ |
| **EVA 战术蜂窝**       | 复刻 `eva_system01`：蜂窝底纹、扫描线大车速、档位六边形、输出功率柱、动态 SYNC 示波器、换挡提示横幅，驻车 / 充电 / 高功率时显示警示带                          | ![EVA 战术蜂窝](nbtheme-replicas/eva_system01/preview_2.png)        | [`eva_system01_43.nbtheme`](nbtheme-replicas/eva_system01/eva_system01_43.nbtheme)    |
| **KTM 赛道 · 大数字**   | 复刻 `ktm_track_big`：斜杠零巨型车速、全宽反色功率尺带（0–4 kW）、档位阶梯、左右雷达注意 / 警告与 TCS 显示                                      | ![KTM 赛道 · 大数字](nbtheme-replicas/ktm_track_big/preview_2.png)   | [`ktm_track_big_43.nbtheme`](nbtheme-replicas/ktm_track_big/ktm_track_big_43.nbtheme) |
| **BMW iDrive 8**   | 复刻 `bmw_id8`：左右箭形车速 / ePower 仪表随档位变色（节能绿、标准蓝、运动红、X1 金、X2 紫），三角网格与底部光晕、能量回收箭头、READY / 驻车 / 充电状态牌           | ![BMW iDrive 8](nbtheme-replicas/bmw_id8/preview_2.png)         | [`bmw_id8_43.nbtheme`](nbtheme-replicas/bmw_id8/bmw_id8_43.nbtheme)                   |
| **米系 UI**          | 复刻米系固件内置仪表界面：两侧随车速滚动的刻度带、瞬时功率滑条、按档位变色的底部光晕，≥2000 W 切换金色「高能输出」点阵，底栏显示系统 / 故障、左右雷达与 TCS                     | ![米系 UI](nbtheme-replicas/miui_ui/preview_2.png)                | [`miui_ui_43.nbtheme`](nbtheme-replicas/miui_ui/miui_ui_43.nbtheme)                   |
| **赛博朋克 2077 · 骇入** | 灵感来自抖音作者王Ly的视频：「BREACH」骇入协议矩阵、霓虹描边巨型车速、按档位亮起的星形档位徽章、BOOST / OUTPUT 输出功率面板、斜纹警示块与底部功率刻度尺，底栏显示电量、续航、雷达与 TCS | ![赛博朋克 2077 · 骇入](nbtheme-replicas/cp2077_breach/preview_2.png) | [`cp2077_breach_43.nbtheme`](nbtheme-replicas/cp2077_breach/cp2077_breach_43.nbtheme) |
| **MIB 数字座舱** | 原创运动风仪表（不含品牌标志）：折线功率轨道（0–4 kW，红区整条闪红并显示 OVERLOAD）、斜体车速与档位居中、电量环与 POWER / REGEN 双圆环，顶栏续航 / 状态 / BT·WIFI，底栏灯光、时钟、定速、转向、故障与边撑 | ![MIB 数字座舱](nbtheme-replicas/audi_mib/preview_2.png) | [`audi_mib_43.nbtheme`](nbtheme-replicas/audi_mib/audi_mib_43.nbtheme) |
| **极星仪表** | 灵感来自极星 Polestar 数字仪表（不含品牌文字）：深灰底色，两条悬浮深色竖线分成三列且内容左对齐——左列大号车速，中列电量 % / 续航 km / 实时功率 kW，右列灯光、档位、TCS / TEMP / CHG 与边撑，激活为橙色、未激活为灰色，顶部居中时钟；开机动画为星形 logo 渐亮后进入仪表自检 | ![极星仪表](nbtheme-replicas/polestar_design/preview_2.png) | [`polestar_design_43.nbtheme`](nbtheme-replicas/polestar_design/polestar_design_43.nbtheme) |
| **星际航行 · 8BIT** | 原创 8-bit 像素风：星空光粒从车速中央向四周辐射，档位越快（P→A→E→D→S→X1→X2）、车速越高，景深越通透、星流感越强；左侧档位阶梯（当前档放大，上下为相邻暗色档位，换挡带故障风横移），右侧功率 kW 超过 3.5 kW 变橙并抖动；车速超过 45 km/h 进入红色模式，只保留车速与功率（功率移到车速下方）；左上时钟、右上 BT / WIFI，底栏灯光、TCS / TEMP / CHG、闪电电量与续航；开机动画为黑屏渐入曲率飞行、骤停后仪表从消失点飞入，再平滑过渡到当前档位背景 | ![星际航行 · 8BIT](nbtheme-replicas/star_voyage_8bit/preview_2.png) | [`star_voyage_8bit_43.nbtheme`](nbtheme-replicas/star_voyage_8bit/star_voyage_8bit_43.nbtheme) |



> 截图为 480×272 离线预览渲染。EVA、KTM、BMW、米系 UI 四套主题来自 [ninebot-tft-miui-firmware](https://github.com/ampm801031-ux/ninebot-tft-miui-firmware)：EVA、KTM、BMW 复刻自其中的 `.ntm` 主题，米系 UI 复刻自该固件内置的仪表界面。赛博朋克 2077 · 骇入主题的设计受抖音作者 **王Ly** 的视频启发，感谢王Ly。

## 贡献与上游仓库

- **MuoM1ng**：Ninebot_4.3 定制与维护（九号 N3 4.3 寸专属适配、动态壁纸、雷达与 HMI 重构）
- **CBX** ：感谢作为安卓版和Mz130的测试人员
- **ebnOs0**：感谢壁纸贡献，与您的积极适配
- **xmz28**：上游项目 [CarWithin](https://github.com/xmz28/CarWithin) 原作者（TDSCarKit 原生 iOS CarPlay 无线接收框架与底层协议栈）。完分感谢，本项目复用了作者的代码。：）
- **ChaoFro**： 感谢M95C固件贡献
- **an安**：感谢Mz130解限速Dis固件贡献。dy：AN20101230
- **感谢Steam Wallpaper创意工坊的蓝某灵** 借用了您的壁纸作为主题，如有侵权，请联系我删除。作者Steam主页：https://steamcommunity.com/profiles/76561198984749905
- **ampm801031-ux**：上游项目 [ninebot-tft-miui-firmware](https://github.com/ampm801031-ux/ninebot-tft-miui-firmware) 作者（九号 TFT 2.5.15「米系」主题固件与 NTM 主题包）。nbtheme-replicas 中的 EVA 战术蜂窝、KTM 赛道 · 大数字、BMW iDrive 8 复刻自该仓库的 NTM 主题，米系 UI 复刻自该固件内置的仪表界面，感谢开源！
- **王Ly**（抖音作者）：nbtheme-replicas 中的赛博朋克 2077 · 骇入主题受其抖音视频启发制作，感谢灵感
- 上游社区贡献者：**Margele**、**ZaNgVVB**、**chang797**

上游与参考项目：NinebotDash、[CarWithin](https://github.com/xmz28/CarWithin)、ninebotdebug。沿用 [AGPL-3.0](LICENSE)，第三方组件声明见 [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt)、LICENSES 和各组件目录。
Ninebot 相关名称、协议和固件仍归各自权利人所有。

## 免责声明

- 本仓库内容仅用于个人学习、研究与**自有设备**的固件备份/恢复。
- 仓库内固件的著作权及其他知识产权归原权利人（九号公司）所有，本仓库仅作个人留档，不主张任何权利。
- 请勿将本仓库内容用于商业用途、二次分发或任何不当用途。因下载、刷写或使用这些文件造成的设备损坏、数据丢失或其他损失，由使用者自行承担，仓库作者不承担任何责任。
- 若权利人认为本仓库内容侵犯了您的权益，请通过 Issue 或 [2798090162@qq.com] 联系，核实后会尽快删除相关内容。
