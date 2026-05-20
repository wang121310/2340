# Debug Session: uart-wakeup-resume
- **Status**: [OPEN]
- **Issue**: 上电前 WAKEUP 拉低时 UART 正常；之后若 WAKEUP 拉高，再次拉低后 UART 不能恢复，只有重新上电才恢复。
- **Debug Server**: N/A (firmware local instrumentation)
- **Log File**: N/A (firmware local instrumentation)

## Reproduction Steps
1. 上电前将 `P0_0` 拉低，确认 UART 正常。
2. 运行过程中将 `P0_0` 拉高，确认 UART 进入非工作态。
3. 再次将 `P0_0` 拉低，观察 UART 未恢复。

## Hypotheses & Verification
| ID | Hypothesis | Likelihood | Effort | Evidence |
|----|------------|------------|--------|----------|
| A | WAKEUP 中断在拉高后没有再次触发，`wakeupCheckPending` 未更新 | Medium | Low | Pending |
| B | 主循环看到 WAKEUP 电平变化了，但没有再次进入 `ttc_uart_wakeup_handler()` | Medium | Low | Pending |
| C | 再次进入了 `ttc_uart_wakeup_handler()`，但 UART 硬件/FIFO/LSR 状态未恢复 | High | Low | Pending |
| D | UART 实际恢复了 RX，但 TX 队列或 `INT_PIN` 状态阻塞了通信，看起来像 UART 没恢复 | Medium | Medium | Pending |
| E | `P0_0` 配置在初始化后被其他逻辑覆盖，读到的电平与真实引脚不一致 | Low | Medium | Pending |

## Log Evidence
- Instrumentation points added in `board/evb/ttc_ble_peripheral/TTCGroup/src/ttc_uart.c`
- `G`: entered `GPIO0_Handler`
- `P`: `ttc_uart_process()` detected WAKEUP active and will enter wakeup flow
- `p`: `ttc_uart_process()` detected WAKEUP inactive and will enter sleep flow
- `W`: entered `ttc_uart_wakeup_handler`
- `S`: entered `ttc_uart_sleep_handler`
- `L`: UART line-status interrupt observed
- UART text format: `[WUDBG] e=<tag> irq=<...> proc=<...> wh=<...> sh=<...> pin=<...> ue=<...> iid=<...> lsr=<...> uirq=<...> uls=<...>`

## Verification Conclusion
- Pending
