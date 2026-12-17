# Task timeline viewer

View live or previously saved ESP32-S3 serial traces. Requires Node.js; no npm
dependencies, hardware connection, firewall changes, or port forwarding.

From `controllers/`:

```sh
node tools/analysis/live.mjs tools/analysis/captures/<recording>.svraw
```

Open `http://127.0.0.1:8765/`. The viewer follows a growing file automatically.
For a completed file, drag **Replay position** to inspect any part of the
recording. **Return to latest** jumps back to its end. Select a 10 ms, 100 ms,
1 second or 5 second window. The CPU totals cover the full recording, not just
the selected window.

Recordings are binary `.svraw` files, not graph screenshots. Keep them to reopen
later without the controller connected. The `captures/` directory is ignored by
Git; copy recordings elsewhere for long-term backup. Original Windows recordings
are also retained in `%LOCALAPPDATA%\cslab-analysis\`.

Capture defaults to one minute and a unique timestamped filename. See the
[firmware and Windows COM5 capture instructions](../../main-controller/analysis/README.md).
Any reported overflow means incomplete data; precise CPU totals are unreliable.

```sh
node --test tools/analysis/decoder.test.mjs
```
