# Required ESP-IDF/NimBLE patch

`nimble-ble_uuid_cmp-null-check.patch` fixes a crash (GATT-1 in the Obsidian bug
tracker): `ble_gatts_start()` can pass a NULL `ble_uuid_t *` into
`ble_uuid_cmp()`, which dereferences it unconditionally and panics
(Guru Meditation Error / Load access fault) with no null check in release
builds (`VERIFY_UUID` only asserts when `BLE_HS_DEBUG` is on).

This lives in the vendored NimBLE submodule inside your ESP-IDF install
(`$IDF_PATH/components/bt/host/nimble/nimble`), **not** in this project's
git history, so it has to be reapplied any time ESP-IDF is freshly installed
or that submodule is reset.

## Apply it

```sh
cd "$IDF_PATH/components/bt/host/nimble/nimble"
git apply /path/to/esp32_gatt_debug/patches/nimble-ble_uuid_cmp-null-check.patch
```

Then do a full rebuild (`esp32-idf-reset && idf.py build`, or at least
`idf.py fullclean && idf.py build`) so the patched object file is picked up.

## Check whether it's already applied

```sh
cd "$IDF_PATH/components/bt/host/nimble/nimble"
git diff --stat -- nimble/host/src/ble_uuid.c
```

If that prints a diff, the patch (or an equivalent fix) is already present.
