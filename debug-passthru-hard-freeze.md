# Debug Session: passthru-hard-freeze

Status: [OPEN]

## Symptoms
- Under bidirectional large-packet passthrough (`244` bytes), runtime eventually freezes.
- User reports the latest pasted log is already the final log before freeze.
- Recent final lines still show:
- `pt:notify-done=...`
- `pt:notify-send=...`
- `ble:profile-write`
- `main:rx-raw`

## Hypotheses
- H1: Freeze happens inside UART RX path after `main:rx-raw`, such as buffer handling or command/passthrough dispatch.
- H2: Freeze happens inside `ttcTxQueue_check()` / queue iteration, causing a tight loop or corrupted queue state.
- H3: Freeze happens because `server_send_data()` or notify submission path enters a blocking/fault state under sustained load.
- H4: Heap/queue structure becomes corrupted after long-term dynamic allocation/free, causing a later hard freeze instead of a clean send failure.

## Evidence Plan
- Instrument around:
- UART RX -> passthrough write entry/exit
- queue check entry/exit
- queue write/read counts and result
- notify send return path
- profile write callback entry/exit

## Instrumentation Added
- Added `txq:depth` in `ttcTxQueue_check()` when recursive depth reaches `32+`
- Added `txq:recurse` in `ttcTxQueue_check()` when recursion continues under high backlog (`queueNum >= 64`)
- Goal: verify whether the new CC2340-like `sendConfirm = 0` path causes deep recursive draining and stack exhaustion

## Verification
- User reports passthrough is currently working after rebuild with the latest changes.
- Stress test duration: about `1.5` hours.
- Current result: no disconnect observed, and passthrough remains functional.
- Since the freeze did not reproduce, H1/H2/H3/H4 are not newly confirmed in this round.
- Combined with prior evidence, the latest behavior strongly suggests the queue-cap + resource-driven send-path changes mitigated the original long-run failure mode.

## Notes
- No business-logic fix before runtime evidence confirms one hypothesis.
