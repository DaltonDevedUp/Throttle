# Ordered Windows x64 process-attach fixture

Run `./build.sh` with MinGW-w64 GCC. The fixture uses ordinary PE TLS directory registration. Two callbacks run in list order on process attach: callback 1 increments a zero-initialized marker by 11; callback 2 increments it by 12 only when the marker equals 11. The real entry exits 76 unless the marker is 23.

Success consumes one little-endian uint64 and writes `((input ^ 0x5448524f54544c45) * 37 + marker) mod 2^64` as one little-endian uint64; then exits 73. Read and write failures exit 75 and 74 respectively. No other files are accessed by the fixture. The addresses below describe the current linker output, not any runtime convention.

- SHA-256: `ba5673b6a282f91c5f82c3a60b45ed7e588b4329c31f1f19c751ad0144bab509`.
- Image base 0x140000000, section alignment 0x2000.
- TLS directory RVA 0x4000, callback array RVA 0x4080.
- Callback RVAs 0x2000 then 0x2014, entry RVA 0x2033, marker RVA 0xa000.

The original alternate preferred base is retained as a separate diagnostic: `TLS_IMAGE_BASE=0x180000000 ./build.sh` reproduces SHA-256 `2eb63606a3d48ec54035316130c43adb58528e70129507195e0984ed49db450b`. That variant passed the stock x64 Wine reference but the staged ARM64 Wine loader did not dispatch it to the bridge; the current default fixture isolates ordered callback execution without claiming that alternate-base issue is resolved. Rerun `./build.sh` to restore the default binary afterward.
