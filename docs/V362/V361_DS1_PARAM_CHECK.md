# V361 read-only feasibility check of route 1: DS1 parameter IDs vs the DAX3 engine

Date: 2026-12-26
Nature: read-only static analysis; no module change, no source change, no flashing, no experiment started
Conclusion: **of 36 DS1 parameter IDs, DAX3 accepts 34 (same-named setters) and rejects 2; one of those two is actually used by the GPro configuration. Per the criterion → stop at this step.**

---

## 1. The two libraries compared

| Engine | File | md5 | Size |
|---|---|---|---|
| DS1 (GPro stock / current) | module `system/vendor/lib64/libswdap.so` (= the one in the 1.0.6 package lib64/soundfx) | `bc32b213f4b1a80d4b99acd74a3fb39c` | 1,405,056 |
| DAX3 (Lunaris / ROM built-in) | `/vendor/lib64/soundfx/libswdapaidl.so` | `9a0fde9869c0e97a13d1400aa991f139` | 2,722,456 |

What was compared is the same-named parameter entry on both sides:

- DS1: `dolby::Dap2Process::setParam(DapParameterId, int const*, int)` (0xb010c)
- DAX3: `dolby::Dap2Process::setParam(int, int const*, int)` (0x27db88)

Both dispatch through a 4-byte 4CC (e.g. `dplp`, `dvla`, `beon`) comparison tree, and on a hit `bl` to the matching `dap_cpdp_*_set`.

## 2. Method

1. Disassemble both `setParam` with llvm-objdump.
2. Write a read-only AArch64 dispatch simulator (sim.py, only runs the comparison tree/branches/table lookups/jumps, no side effects):
   a hit that `bl`s to a concrete `dap_cpdp_*_set` counts as "accepted", reaching `w23=-2` return counts as "rejected".
3. Extract all ASCII 4CC constants from both functions (DS1 60, DAX3 99, union 113) and check them one by one.
   Also compared the `dap_cpdp_*_set` symbol sets exported by the two libraries with `llvm-nm`.

Note: DAX3's `setParam` has some runtime gating bytes like `ldrb w8,[x19,#0xfa]`, the simulation takes 0;
the 34 common items below do not go through these gates, the conclusion is independent of runtime state.

## 3. Results

**DS1's `setParam` directly accepts 36 4CCs**; of those **34 are also accepted by DAX3, landing on the same-named setter** (same name, same arguments):

```
dplp dvla dvle dvli dvlo dvme dvmc preg pstg
beon becf bexe bexf geon ieon ceon aoon deon
aron arod arde artp ngon poon dfsa dhsa dhfm
vbsg vbog mave miee mdee mdle msce
```

**The 2 that DS1 accepts and DAX3 does not**:

| 4CC | DS1 landing | Note |
|---|---|---|
| `arra` | `dap_cpdp_regulator_relaxation_amount_set` | **GPro's `dax-default.xml` has `<regulator-relaxation-amount>` (4 places)**; DAX3's exported setters have no `relaxation_amount` |
| `vcbf` | `android::VectorImpl::clear` + `appendArray` | not a cpdp setter, it stores an array at `this+0xa0` (complex equalizer coefficient cache); DAX3 does not accept this ID |

**Reverse: DAX3 has 22 setters DS1 does not** (new DAX3 features; does not affect "does it accept DS1's IDs",
but shows the two generations' parameter sets are not a superset relation): hearing protection 5, virtual bass rolloff/harmgains/blend/compressor,
bass mbdrc, regulator distortion slope / sibilance, advanced virtualizer, rs, ltrt3d etc.

## 4. Ruling (per the rule given)

> Parameter IDs do not match → stop at this step, do not enter implementation; if they match → open a separate branch.

- of 36, **34 match** (same-named setter), **2 do not**;
- among them `arra` (regulator-relaxation-amount) is a configuration item GPro's `dax-default.xml` actually uses,
  not a minor corner;
- per the rule this counts as "do not match" → **stop, do not enter an experimental implementation**, v4final stays as is.

## 5. Two things to decide first if we ever want to continue (neither done)

1. `arra`: DAX3 has no same-named setter; whether to remove it or rename it (e.g. in a 4CC table with high-bit characters) needs another round of comparison.
2. `vcbf`: DS1 stores the complex equalizer coefficient array at `this+0xa0`; which path DAX3 takes needs confirming.

## 6. Review material

- Tools shipped in this directory: `sim.py`, `scan.py`.
- **The input listings are not shipped**: `ds1_setparam.txt`, `dax3_setparam.txt`, `ds1_full.txt`, `dax3_full.txt`
  are machine-code disassembly of proprietary libraries and must not be redistributed.
  Generate them yourself with `objdump` from the library on your own device (or your own dump).
- Unchanged: module dir, v4final source and shim, `final/`, `github/`, `v359/`.
