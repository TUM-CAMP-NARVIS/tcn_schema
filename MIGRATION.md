# Migration notes

One note per release, newest first. Each note says what changed on the wire and in the generated code, and what every
consumer has to do.

| Release | Note | Wire |
|---|---|---|
| **0.11.1** (in preparation) | [MIGRATION-0.11.1.md](docs/migration/MIGRATION-0.11.1.md): stream descriptors move from `cfg/desc` to `cfg/dsc`; `SIS_PARK_REASON_UNFED` (#97), `blocked_by` comments (#96). | additive; **descriptor key renamed** |
| **0.11.0** | [MIGRATION-0.11.0.md](docs/migration/MIGRATION-0.11.0.md): the log of the 0.11 work, per consumer; 0.11.0 is rc2 plus comment-only clarifications (#83, #88). Decisions: [docs/proposals/0.11-decisions.md](docs/proposals/0.11-decisions.md). | **break** (lockstep) |
| **0.11.0-rc2** | rc1 plus the consumer findings: UNKNOWN union cases, the MARKER query, optional `CameraSensor.coord`, contract-library checks, `sanitize.h`, goldens installed ([MIGRATION-0.11.0.md](docs/migration/MIGRATION-0.11.0.md), Plan 7). | **break** (lockstep) |
| **0.11.0-rc1** | The release candidate; consumers regenerate and run their checklist ([MIGRATION-0.11.0.md](docs/migration/MIGRATION-0.11.0.md) §2). | **break** (lockstep) |
| 0.10.7 | [MIGRATION-0.10.7.md](docs/migration/MIGRATION-0.10.7.md) | additive |
| 0.10.6 | [MIGRATION-0.10.6.md](docs/migration/MIGRATION-0.10.6.md) | additive |
| 0.10.5 | [MIGRATION-0.10.5.md](docs/migration/MIGRATION-0.10.5.md) | see note |
| 0.10.4 | [MIGRATION-0.10.4.md](docs/migration/MIGRATION-0.10.4.md) | see note |
| 0.10.3 | [MIGRATION-0.10.3.md](docs/migration/MIGRATION-0.10.3.md) | see note |
| 0.10.2 | [MIGRATION-0.10.2.md](docs/migration/MIGRATION-0.10.2.md) | see note |
| 0.10.1 | [MIGRATION-0.10.1.md](docs/migration/MIGRATION-0.10.1.md) | additive |
| 0.10.0 | [MIGRATION-0.10.0.md](docs/migration/MIGRATION-0.10.0.md) | **break** |
| 0.9.3 | [MIGRATION-0.9.3.md](docs/migration/MIGRATION-0.9.3.md) | additive |
| 0.9.2 | [MIGRATION-0.9.2.md](docs/migration/MIGRATION-0.9.2.md) | see note |
| 0.9.1 | [MIGRATION-0.9.1.md](docs/migration/MIGRATION-0.9.1.md) | see note |
| 0.9.0 | [MIGRATION-0.9.0.md](docs/migration/MIGRATION-0.9.0.md) | see note |
| 0.8.0 | [MIGRATION-0.8.0.md](docs/migration/MIGRATION-0.8.0.md) | see note |
| 0.7.0 | [MIGRATION-0.7.0.md](docs/migration/MIGRATION-0.7.0.md) | see note |
| 0.6.0 | [MIGRATION-0.6.0.md](docs/migration/MIGRATION-0.6.0.md) | see note |
| 0.5.0 | [MIGRATION-0.5.0.md](docs/migration/MIGRATION-0.5.0.md) | see note |
| 0.4.0 | [MIGRATION-0.4.0.md](docs/migration/MIGRATION-0.4.0.md) | see note |
| 0.3.0 | [MIGRATION-0.3.0.md](docs/migration/MIGRATION-0.3.0.md) | see note |
