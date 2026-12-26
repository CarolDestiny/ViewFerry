# Memory used by the retained window log

**English** · [简体中文](zh/observation_storage.md)

After 200,000 progress updates, the median private commit before a paged read
fell from **36.375 to 13.590 MiB** on this machine. Every original revision
remains readable. The public `ObservationChange` and VFRO v1 formats are
unchanged.

## What changed

The [host log](../../source/observation/src/observation_history.hpp) groups
entries in blocks of 256. It stores the window once and derives each
revision from its position. Each record keeps its kind, identities and one
string. Property records keep an explicit byte boundary between name and
value so empty values, UTF-8 and embedded zero bytes survive. The first
block grows on demand. Subsequent blocks reserve the space for 256 entries.
Growing the index moves block owners without moving the completed entries.

The [equivalence test](../../source/observation/test/history_equivalence.cpp)
checks 1,058 changes against the records originally returned by the host,
including deep subtree removal and block boundaries. It checks full, paired
and paged reads, historical snapshots and the encoded bytes of filtered and
unfiltered deliveries. The same test passed against the previous log.

## Measurement

Windows 11 build 26300, x64 MSVC 19.51 Release, isolated desktop, hidden
window with one progress bar. The [read probe](../../toolchain/history_probe/main.cpp)
ran the [same workload](observation_pages.md) on `479bb1c` and on a copy
with only the observation storage changes. Each combination used five
independent processes. The two builds alternated order between rounds.
Every run checked revision 11 through 200,010.

| Median of five trials | Previous full | Blocked full | Previous paged | Blocked paged |
| --- | ---: | ---: | ---: | ---: |
| Private commit before read, MiB | 36.430 | 13.586 | 36.375 | 13.590 |
| Additional private commit sampled while holding results, MiB | 32.113 | 32.113 | 0.000 | 0.164 |
| API read time, ms | 6.435 | 6.050 | 6.324 | 5.104 |
| Longest read call, ms | 6.435 | 6.050 | 0.088 | 0.089 |
| Read, verification and sampling, ms | 14.911 | 15.344 | 13.028 | 11.260 |
| Time for 200,000 writes, ms | 2565.625 | 2633.122 | 2691.974 | 2756.568 |

A full result still needs 33,600,000 bytes for the public records. A page
of 1,000 records takes 168,000 bytes. The allocator can reuse already
committed memory, which explains why a page can register zero extra
commit. The process measurements include the application and system
libraries. They exclude interval peaks between samples. Timing includes
synchronous UI dispatch and varied across runs. This test supports the
memory improvement for short numeric updates. It does not establish a
general speedup. Total history still grows with the number and size of
changes until the window runtime is destroyed.

## Reproduce

Use the [full and paged commands](observation_pages.md#reproduce) in
separate build directories for the two revisions. Run each of the two
read modes five times, alternating builds, and compare
`private_before_bytes` at the same write count. Use
`ctest --test-dir build -R observation.history_equivalence` in a build with
testing enabled to check record and frame equivalence. The local
measurement logs are under `build/compact-match/`.
