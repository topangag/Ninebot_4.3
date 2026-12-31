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

### 从 Asuka OS 3.9.18（V50）升级到 [OS 4.1 V146](https://github.com/topangag/Ninebot_4.3/releases/tag/1.2.7)

以下汇总 V51–V146 的累计变化。配套应用为 **iOS 1.2.7（Build 74）** 和 **Android 0.1.8**，两端功能有差异，详见下方说明。

> **V146 为停车测试预发布版。** 主机回归 80 项全部通过，QEMU 已验证 MiOS 启动、切页和档位显示。实车帧率、驻坡信号、手机到仪表的完整导入流程及官方九号 App 兼容性仍待复测。[查看验证记录与截图](firmware/OS4.1-V146/)

#### 仪表上有哪些变化？

| 功能 | 相比 3.9.18 的变化 |
| --- | --- |
| **主页与主题** | 新增内置 MiOS「米系光域」，可切换纯黑、居中星环和自定义 A/B/C。移除旧版 Asuka 动态壁纸，旧配置迁移至星环。自定义主题也可进入统一的「正在播放」页面。 |
| **MiOS 骑行界面** | 加入分段车速、连续功率与能量回收指示、随加速变化的光场和隧道动画。根据车速变化估算纵向 G 值，结合车辆姿态显示倾角，并在主页角落显示天气。 |
| **档位、灯光与充电** | 区分 P 驻车、绿色 H 驻坡和橙色 R 倒车，倒车优先显示。更新远光灯、雨雾灯图标和充电动画。音乐页为驻车档和灯光提示预留位置。 |
| **快捷菜单与设置** | MiOS 底部横向菜单可切换投屏、主页、音乐和设置，启用雷达时增加对应入口。闲置 4 秒后收起，紧急提示出现时立即让位。设置页改为可展开的分类栏与详情区，支持页面预览和原位切换开关。 |
| **星环与本次骑行** | 调整车速弧线、侧栏图标、换挡和进场动画。在星环主页可查看本次骑行的能耗与均速，进入音乐页后仍保留关键车辆状态。 |
| **音乐与专辑封面** | 新增全景「正在播放」界面，配合封面渐变背景、播放进度和动态音符。支持高清封面分片传输，同曲同图不再重复刷新，保留原有 51×51 封面兼容路径。 |
| **无线投屏** | 更新 CarPlay / CarLife 待机页，去掉进入投屏时的遮罩。调整首帧显示、重复帧识别、退出投屏后主页恢复，以及告警打断后的画面切换。 |
| **壁纸与开机动画** | 按成功解码的帧推进动画。MiOS 持续解码失败时跳过动画，避免误播 Asuka 标志。修复从 MiOS 首次向空槽导入壁纸可能失败的问题，并改进大文件分段校验和导入错误记录。 |
| **切页与流畅度** | 增加跟随屏幕刷新的滑动转场。V146 将标准转场从 254 ms 缩短至 198 ms，快速转场从 174 ms 缩短至 144 ms。切页时保留可复用的图片缓存，减少主页因偶发慢帧持续降频的情况。 |

#### 手机应用同步更新

**iOS 1.2.2 → 1.2.7**

- **壁纸市场与自定义导入**　可在线浏览、下载和缓存仓库主题，也可从相册裁剪 480×272 壁纸、导入本地 `.nbtheme`，或从视频抽帧制作开机动画。推送前可查看动画帧数、帧率、时长和包大小，选择 A/B/C 目标槽位。
- **音乐封面**　完善 iAP2 封面订阅、文件接收和切歌匹配。仪表支持高清封面时，优先发送 256×256 或 192×192 的 JPEG，单张不超过 24 KiB。
- **投屏与连接**　根据视频帧大小动态调整 JPEG 压缩质量，减少超出传输预算时的重复编码。读取仪表日志时优先连接当前 Wi-Fi 网段，加入连接超时和取消操作，处理导出长时间无响应的问题。
- **日志导出**　从「导出日志」选择仪表 CSV 或 App 运行日志 TXT，分别用于检查仪表状态和手机连接过程。

**[Android 0.1.8](https://github.com/topangag/Ninebot_4.3/releases/tag/android-v0.1.8)**

Android 端补齐导航与音乐双卡片、专辑封面、A/B/C 主题槽位选择和仪表日志 CSV 导出。这一版对齐的是 iOS 1.2.2 与 OS 3.9.18，未同步后续 iOS 壁纸市场和高清封面功能。

<details>
<summary>展开查看各阶段的固件改动与技术细节（V51–V146）</summary>

| 版本阶段 | 主要改动 |
| --- | --- |
| **V51–V64 · 启动与投屏** | 等待显示就绪后启动动画，检查解码结果并限制等待时间。调整 CarPlay 首帧提交、双缓冲保护、空闲帧缓冲复用和后台界面刷新。增加 GE2D 自检、缓存一致性检查、超时处理和内存压力日志，精简固件体积。 |
| **V65–V75 · 主页渲染** | 迁移旧壁纸设置，加入主题解码内存不足时的恢复路径。对壁纸、局部动画和星环组件按需使用 GE2D，补充缓冲区生命周期保护、故障熔断和 CPU 回退。 |
| **V76–V85 · 显示切换与调度** | 分开管理主页、投屏和后台页面的刷新。增加首帧快照检查、重复帧识别、告警切换、内存碎片分级及低内存恢复。主页按最高 60 FPS 目标调度，记录实际换帧、慢帧、冷启动与空闲负载。 |
| **V86–V99 · 设置与交互** | 重做设置分类、开关、侧栏和页面缩略图。调整按键响应、音乐进场和投屏退出时的缓存恢复。对多类界面动画加入硬件加速和重复绘制检查，减少无变化控件的刷新。 |
| **V100–V111 · 主题与音乐** | 优化动态主题的解码、局部更新和资源读取，修复退出快捷菜单后数字位置异常及部分 YUV420 图片兼容问题。统一音乐入口，加入全景音乐页、主页天气和本次骑行视图，精简旧侧栏资源。 |
| **V112–V124 · MiOS** | 引入米系光域、纯黑设置页、动态仪表和横向快捷菜单。调整进场节奏、焦点回弹与标签位置，移除横贯屏幕的遮罩。用无损索引图复用隧道和阴影素材，保留原有动态效果。 |
| **V125–V135 · 内存与显示同步** | 设置中加入内存扩容选项。图像解码池扩展到 5 个内存区、128 个分配槽，按可用空间选择合适的区域。保留原厂连续内存配置及 OTA 隔离。加入垂直同步等待和超时回退，用双缓冲绘制 MiOS 光效。 |
| **V136–V142 · OS 4 内存管理** | 引入 AMM，统一跟踪内存分配与释放，支持分段存储和限量整理。按场景管理图片缓存，增加显示中断等待保护和延迟唤醒恢复。滑动期间延后全景背景合成，封面分片收齐后再替换当前画面。 |
| **V143–V146 · 高清封面与稳定性** | 加入高清 JPEG 封面接收和解码。调整后台投屏时的内存回收、切页快照分配及缓存清理频率。修正 MiOS 开机动画与空槽导入，补齐 H 驻坡和档位变化日志，调整转场时长与主页降频策略。 |

**性能说明**　60 FPS 是调度上限。GE2D 仅在自检、缓冲区和运行条件满足时启用相应操作。V145 与 V146 在相同 QEMU 主页采样窗口均记录到 178 次换帧，尚无稳定帧率提升的实车结论。转场动画时长也不等同于按键到画面响应的延迟。

[固件源码](firmware/OS4.1-V146/os3_v146/) · [构建报告](firmware/OS4.1-V146/build_report.json) · [V145 对照数据](firmware/OS4.1-V146/evidence/compare145.json) · [V146 对照数据](firmware/OS4.1-V146/evidence/compare146.json)

</details>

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
