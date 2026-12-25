# libesca-core

The frame every ESCA service is built on (SDD-01 in `meta-sparc-esca/docs/sdd/dx-u2100`).

| Part | Does |
| --- | --- |
| `esca::Service` | sd-event loop; owns the bus name only after the objects exist, then `READY=1`; pings the systemd watchdog from the loop itself; SIGTERM/SIGINT stop, SIGHUP reloads; reports its state to esca-healthd and reports it again when healthd (re)appears |
| `esca::Config` | `/usr/share/esca/<name>.conf` → `/etc/esca/<name>.conf` → `/etc/esca/<name>.conf.d/*.conf`; `ESCA_CONFIG_ROOT` for tests |
| `esca::log` | journald with `ESCA_SERVICE` and `ESCA_EVENT`; stderr too on a terminal or with `ESCA_LOG_STDERR` |
| `esca::error` | `vn.sparc.esca.Error.*` names |
| `esca::GuardClient` | `Guard1.RequestAction` with a 200 ms timeout; no answer is a denial |
| `esca::LevelWatcher` | follows `Guard1.LevelChanged` |
| `esca::Sha256` | for the Event Log chain and engine cache keys |

Every service accepts `--session` (session bus, development), `--config FILE`
and `--log-level LEVEL`.

## Build and test

    cmake -B build && cmake --build build && ./build/esca-core-test

Built by the `esca-core` recipe in meta-sparc-esca.
