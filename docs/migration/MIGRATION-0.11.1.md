# Migration to tcn_schema 0.11.1

**Status: `0.11.1`, released 2026-12-13** (the change-over is tracked in
[#103](https://github.com/TUM-CAMP-NARVIS/tcn_schema/issues/103)). 0.11.1 renames one key family and appends one enumerator. No struct or wire
layout changes, the annotation stays `tcn_schema=0.11`, and `kProtocolBreak` stays 99, so 0.11.0 and 0.11.1 peers accept
each other's payloads.

**The rename is still an interop break for stream descriptors.** Nothing refuses a peer that uses the old key: an
engine that does not read the key a tracker announces on leaves its relations PENDING + AWAITING_DESCRIPTOR, without an
error. Follow the order in §2.

## 1. Changes

### `cfg/dsc` is the one descriptor key family

| | Up to 0.11.0 | 0.11.1 |
|---|---|---|
| `tcn::sqe::descriptor_key(client, device)` | `{client}/cfg/desc/{device}` | `{client}/cfg/dsc/{device}` |
| `tcn::sqe::keys::kDescriptorFamily` | `/cfg/desc` | `/cfg/dsc` |
| The engine's own streams | `sqe/{engine}/cfg/desc/{handle}` | `sqe/{engine}/cfg/dsc/{handle}` |

- **One spelling for every stream:** trackers, video, meshes, persons, body, eyes and hands. Data (`str/…`), calibration
  (`cfg/cal/…`) and marker (`cfg/marker/…`) keys do not change.
- **The spelling no longer tells the wire profiles apart.** The tcnart profile used `cfg/desc` and the artekmed profile
  `cfg/dsc`. Code that infers a profile from the key needs another discriminator, such as the `_image_bitstream` suffix.
- **Two streams of one device can collide.** A producer that announced one stream on `<root>/cfg/dsc/<name>` and another
  on `<root>/cfg/desc/<name>` now has both on one key, and the last one wins. Give them different names, or announce one.
- **Capability `descriptor_dsc`** (`capability::kDescriptorDsc`): the engine reads `cfg/dsc`. A client that announces
  trackers should report an engine without it, instead of waiting for a descriptor the engine never sees.
- **`stream_descriptor_topic`** (`SRNode`, `SREdge`) must name exactly the key the descriptor is announced on. Stored
  graphs, exports and configuration files may still hold the old spelling.

### `SIS_PARK_REASON_UNFED` (#97)

- **Appended to `SISParkReason`, ordinal 7** (`tcn::sqe::ParkReason::Unfed`): the route crosses a derived relation whose
  producing stream is not running here, or whose topic is not adopted. It does not resolve by waiting: the producer must
  run, or the stale edge be removed. `detail` names the derived relation.
- **Sent to every client, without gating.** A 0.11.0 reader reads it as UNKNOWN (E6); a JSON reader
  that refuses an unknown enumerator has to do the same before the engine sends it. The engine lists the capability
  `park_unfed` (`capability::kParkUnfed`), so a client knows the value can appear.

### Comments only

- **`SIS_PARK_REASON_WITHDRAWN` (#97):** a frame, relation, or stream (template or tracked hop) the route depends on is
  no longer present or no longer active; it resumes when that is back. `detail` names it.
- **`blocked_by` under AWAITING_DESCRIPTOR (#96):** it names only the relations whose descriptor is awaited, never the
  route's uncalibrated edges. It is empty for a template target whose descriptor has not been adopted; `detail` then
  names the awaited descriptor key.

## 2. Order of the change-over

1. **Prepare.** HTA removes its key collisions. Every reader (tcnart, HTA, web) accepts both spellings and stops
   inferring the profile from the spelling.
2. **Release** tcn_schema 0.11.1.
3. **Engine.** It accepts both spellings, treats `cfg/desc` as `cfg/dsc`, announces its own streams on both, and warns
   once per client and key about `cfg/desc`. It is **not deployed to a site that runs an affected HTA setup before
   HTA's collision fix is there**, because treating both spellings as one key is what triggers the collision.
4. **Writers,** in the maintenance window: sqe_client_cpp, then tcnart and HTA, rebuilt against 0.11.1.
5. **ACLs** that allow only `cfg/dsc`, once the engine's `cfg/desc` warnings have stopped.
6. **Drop `cfg/desc`** from the engine and the readers, in a later release.

## 3. Per consumer

### SQE engine (spatial_query_engine_rs)

- [ ] Subscribe to and GET both key families, scoped key expressions included; treat `cfg/desc` as `cfg/dsc` in
  descriptor topics, declarations, stored graphs, marker lookups and withdrawals.
- [ ] A delete on the old spelling does not withdraw a descriptor that is live on the new one.
- [ ] Announce the engine's own streams on both spellings for one release.
- [ ] Warn once per client and key on `cfg/desc`; list `descriptor_dsc`.
- [ ] Send `SIS_PARK_REASON_UNFED` and list `park_unfed` (#97). A route left with only loop edges stays WITHDRAWN: its
  producers run, and what is missing is the relation beneath them.
- [ ] `blocked_by` names only the awaited relations under AWAITING_DESCRIPTOR (#96).

### sqe_client_cpp

- [ ] Rebuild and release against 0.11.1; the key comes from `descriptor_key`. Update the tests that spell `cfg/desc`.
- [ ] Report an engine without `descriptor_dsc` when a client announces a descriptor.

### tcnart

- [ ] Readers accept both spellings (video, geometry and person receivers, the environment spec, the Unity and Unreal
  hosts); the profile is no longer inferred from the spelling (`features/src/video/stream_lookup.cpp`).
- [ ] Writers: rebuild against 0.11.1, and move the tcn profile's own key (`wire/src/topics.cpp`,
  `features/src/video/chains.cpp`, body descriptors) to `cfg/dsc`.
- [ ] Show `ParkReason::Unfed` as "the producer is not running", not as a wait.

### HTA (holoscan-tcn-applications)

- [ ] Remove the collisions first: a pose publisher and an SQE tracker with one root and one device name. The fix ships
  before, or together with, the first build against 0.11.1: `descriptor_key` then puts both descriptors on one key, and
  no engine can tell them from one device revising its descriptor.
- [ ] Readers accept both spellings (`xr_body` reads tcnart's descriptors).
- [ ] Writers: rebuild against 0.11.1, and move the tcnart profile to `cfg/dsc`
  (`libs/transport/zenoh/src/wire_profile.cpp`, `person_track_publisher_op.cpp`, `xr_body_op.cpp`).

### web (tcn_web_controller)

- [ ] `packages/tcn-zenoh/src/streams/stream-list.ts` derives `cfg/dsc` for both profiles and accepts both while the
  writers change over.
- [ ] Regenerate for `SIS_PARK_REASON_UNFED`.

### IVA

- [ ] Nothing for the key: no descriptor key was found in the pipeline. Pin 0.11.1 with the next rebuild.
