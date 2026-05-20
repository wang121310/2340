# Debug Session: uart-wakeup-low

Status: OPEN

## Symptom
- `WAKEUP` 拉低后，UART 仍不可正常收发。

## Expected
- `WAKEUP` 进入有效电平后，UART 立即恢复可用。

## Hypotheses
- H1: `WAKEUP_PIN` 实际电平判断或有效电平配置与硬件相反，导致拉低后仍走了 sleep 分支。
- H2: `GPIO0_Handler()` 有进入，但 `ttc_uart_fast_wakeup()` 没有真正恢复 UART RX 中断。
- H3: DLPS 唤醒后 `System_Handler()`/PAD 切换与 GPIO 中断路径冲突，UART 外设没有恢复到可工作状态。
- H4: UART RX/TX 引脚在 `WAKEUP` 门控或 DLPS 退出后 pinmux/pad 状态异常，导致看似“唤醒了”但串口物理口不通。
- H5: `ttc_uart_process()` 收到了唤醒事件，但后续又被 `ttc_uart_handle_wakeup_pin()` 重新判定为休眠，导致 UART 立刻再次关闭。

## Plan
- 先只加最小化调试埋点，确认 `WAKEUP` 电平、GPIO 中断、DLPS 唤醒、UART 使能状态的实际执行路径。
- 基于证据判断根因后，再做最小修复。

## Progress
- 已加入 `WUDBG` 埋点，但当前环境无法抓取 `DBG_DIRECT` 输出。
- 结合用户提供的 SDK 方案，已将实现向“独立控制脚 + DLPS enter/exit 回调”对齐。
- 已补充 UART TX/RX pad 在 DLPS 进入/退出时切换 `PAD_SW_MODE` / `PAD_PINMUX_MODE`。
- 已移除 `ttc_uart_process()` 内对 `WAKEUP` 的轮询切换，改为 GPIO 中断边沿和 DLPS 回调负责 UART 休眠/恢复。
- 已进一步修正为：`WAKEUP` 拉高只表示“允许进入 DLPS”，不再在 GPIO 中断里直接关闭 UART；UART 仅在真正 `enter DLPS` 时关闭，`WAKEUP` 拉低时仅做快速恢复。
- 已加入 `dlpsAllowed` 状态，GPIO 中断仅更新该状态；`ttc_dlps_enter_check()` 与 `System_Handler()` 已按 SDK 方案使用该状态。
- 发现当前 [listings/app.map] 与 [objects/app.htm] 时间戳早于本次源码修改，现有映射文件为旧构建产物，不能用于判断当前代码是否已成功编译并运行。
