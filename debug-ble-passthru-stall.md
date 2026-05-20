# Debug Session: ble-passthru-stall
- **Status**: [OPEN]
- **Symptom**: Large-packet BLE passthrough works for a while, then passthrough stops; BLE advertising disappears; device cannot reconnect.
- **Reproduction**: Phone connects to device; both directions continuously transfer `244-byte` packets; after several minutes, data forwarding stops; after disconnect, advertising is gone and reconnect fails.
- **Scope**: `board/evb/ttc_ble_peripheral/TTCGroup`

## Hypotheses
- H1: Large-packet passthrough fills the UART/BLE TX queue and a queue state is never recovered, causing the data path to stall while the link still exists briefly.
- H2: Under sustained traffic, a disconnect occurs and the disconnect/advertising restart path is skipped or blocked, so advertising never resumes.
- H3: A memory overwrite or buffer length bug in passthrough/write path corrupts BLE state after enough large packets.
- H4: The main task starves `gap_handle_msg()`/IO message handling during heavy passthrough, so connection supervision or advertising state transitions are not processed in time.
- H5: Notification busy/MTU fragmentation state gets stuck, so BLE->UART or UART->BLE forwarding stops and eventually triggers link loss.
- H6: Bidirectional `244-byte` sustained traffic causes queue growth faster than completion callbacks, leading to allocation failure and later disconnect.

## Evidence Log
- Runtime evidence from user:
- Raw UART data is interleaved with debug text, confirming the debug UART is shared with passthrough output during reproduction.
- `pt:notify-done=0,1,115,14145`
- `pt:notify-send=0,208,114,13937`
- `ble:profile-write` appears while traffic is still active.
- Additional evidence:
- `pt:notify-done=0,1,111,14119`
- `pt:notify-send=0,72,110,14047`
- `pt:notify-done=0,1,112,14151`
- `pt:notify-send=0,172,111,13979`
- `pt:notify-done=0,1,113,14222`
- `pt:notify-send=0,20,112,14202`
- `pt:notify-done=0,1,114,14439`
- `pt:notify-send=0,224,113,14215`
- More evidence:
- `pt:notify-done=0,1,118,13884`
- `pt:notify-send=0,150,117,13734`
- `pt:notify-done=0,1,119,13869`
- `pt:notify-send=0,83,118,13786`
- `pt:notify-done=0,1,121,14036`
- `pt:notify-send=0,49,120,13987`
- `pt:notify-done=0,1,122,14224`
- `pt:notify-send=0,195,121,14029`
- Continued evidence:
- `pt:notify-done=0,1,110,13984`
- `pt:notify-send=0,177,109,13807`
- `pt:notify-done=0,1,111,13997`
- `pt:notify-send=0,97,110,13900`
- `pt:notify-done=0,1,112,14150`
- `pt:notify-send=0,147,111,14003`
- `pt:notify-done=0,1,112,14152`
- `pt:notify-send=0,96,111,14056`

## Interim Analysis
- H5 (`notifyBusy` permanently stuck) is weakened: `pt:notify-done` proves completion callback still happens.
- H6 (queue growth faster than drain) is strongly supported: queue backlog remains around `110+` elements / `14 KB` and trends upward while traffic is ongoing.
- Queue high-water mark keeps increasing to `121~122` elements and `~14.2 KB`, consistent with sustained backlog under bidirectional `244-byte` traffic.
- Queue also stays at a persistent high plateau (`109~112` elements, `13.8~14.1 KB`) even when samples fluctuate slightly, showing the system never catches up under steady load.
- BLE RX path is still active (`ble:profile-write`), so this is not an immediate total link freeze at the sampled moment.
- H3 (immediate overwrite) is not supported by current evidence; issue appears cumulative over minutes.
- Next evidence needed: whether backlog eventually reaches `pt:write-fail`, followed by `ble:disc` and `ble:adv-restart`.

## Fix
- Added queue protection for UART -> BLE passthrough:
- Introduced `PASSTHRU_TX_QUEUE_MAX_BYTES = 4096` in `ttc_config.h`
- In `ttcPassthru_writeData()`, stop accepting new UART data when notify is not enabled or when queued bytes reach the hard cap
- Added `pt:drop-overflow` post-fix probe to verify that overload is now bounded instead of growing unbounded
- Refactored passthrough send path toward the CC2340 design:
- Removed the single-inflight `notifyBusy` gate from `ttc_passthru.c`
- Changed queue mode from `sendConfirm = 1` to `sendConfirm = 0`
- Queue now keeps submitting packets while `server_send_data()` accepts them, and only leaves data queued when the stack rejects a send attempt
- `PROFILE_EVT_SEND_DATA_COMPLETE` now triggers `ttcTxQueue_check()` instead of acting as the sole send-confirm gate

## Root Cause
- The UART -> BLE passthrough queue had no size limit and allocated every chunk dynamically.
- Under bidirectional sustained `244-byte` traffic, UART input rate stayed above BLE notify drain rate.
- As a result, queue backlog stayed around `110+` elements / `14 KB` and kept trending upward, eventually degrading passthrough responsiveness and destabilizing BLE runtime state.

## Verification
- Pending
