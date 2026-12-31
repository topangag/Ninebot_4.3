# 仪表界面渲染维护说明

## 一帧的执行顺序

1. frontend.c 中的 custom_lvgl_hook 先处理电源、按键和直显快速提交，保留原厂后端事件泵。update_cockpit 决定场景和安全提示优先级。不要用动画限帧条件包住这些处理。
2. home_anim.h 维护动画目标和插值。hud_motion.h 负责根据 motion_clock.h 的时间决定是否生成音乐过渡的下一个状态。按键和目标反向可以立即触发。时钟溢出、长帧和低负载用 v98_pace_test.c 覆盖。
3. hud.h 负责常驻控件的创建、隐藏和车辆状态。hud_cards.h 选择显示内容。hud_sidebar.h、hud_trip.h 和 hud_music.h 分别更新侧栏、行程和音乐。播放进度与播放状态变化必须设置 g_meta.dirty，首次经过徽标阈值时强制更新。
4. hud_render.h 只缓存常驻 HUD 的本地几何样式。hud_position 和 hud_size 的槽互相独立，指针冲突后两轴均写入。图标固定槽由 hud_slot_move 单独管理。保持坐标单一写入者，同一控件不要混用 place 和 hud_position，或混用 n3_lv_set_size 和 hud_size。创建阶段初始赋值例外。若改用可销毁控件、更换对象地址或从其他入口重置局部样式，须先使对应缓存失效。动态图片的内容、透明度、告警、投屏缓冲区和车辆数据不依赖这个缓存。
5. frame_dispatch.h 决定何时发出刷新请求、何时记录前台换址。LVGL 执行与屏幕所有权检查保留在 frontend.c。de_dual_layer.h 控制投屏缓冲交接和 VSYNC，禁止复用尚未释放的前台。
6. 所有模块在单一编译单元按依赖顺序引入，避免新增运行时注册表。常驻 Render 数据在 prepare_hud 一次分配，分配失败时返回已有的不可用路径，帧循环不新建这些数据。

## 验证入口

- v99_host.py 包括 v99_render_test.c，覆盖单轴修改、缓存冲突、隐藏、坐标负值与尺寸独立性。audit99/poll_check.py 从实际源码提取定时分支。
- audit99/profile_ui.py 在模拟器中对原厂 LVGL 样式入口计数，--v98 读取上一版。audit99/reverse.py 对照来回切页，audit99/vsync.py 可指定 --shift 50、150、250。
- v99_load.py --trace --long --panel 13 从解码回调注入 600 帧。audit99/summary.py 复核已保存的前台采样摘要。时钟和画面测试用模拟环境，实车还要验证真实显示、按键和官方 App 共存。

## V108

The non-music ring path samples its animation against the same ui_clock and
now_ms as dispatch. New input, changed targets, urgent events, OTA and the
first live frame bypass the new gate. Keep vehicle polling and indicator
updates outside it. Do not gate lv_timer_handler or change display ownership.
The dial and page dots have separate state from hidden cards. Clear geometry
on HUD reset. An inactive sidebar invalidates its width and dot cache.
The GE reuse check applies to the same bound surface on the shrink path only,
with equal even destination sizes and identical opacity. Preserve preemption,
fault quarantine and original GE capability checks before reuse.

From firmware_kit, Test-V108.cmd --batch checks saved traces and host
regressions. Test-V108.cmd --replay regenerates both strict QEMU traces.
audit108/full.py runs the broader regression suite. The stock 1945 inputs,
local SDK and emulator are required.
