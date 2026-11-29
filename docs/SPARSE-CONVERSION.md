# Rootfs sparse conversion for fastboot (stallion userdata)

The Nura rootfs is a plain ext4 image (host-sparse holes, not Android
sparse). Two fastboot behaviors on the flashing host (platform-tools
37.0.1) shape the working procedure; both were verified against AOSP
source, not assumed.

## 1. `fastboot -S` alone is not sufficient for a multi-GB raw image

For a raw (non-sparse) image, fastboot 37 runs `copy_avb_footer()`
(`system/core/fastboot/fastboot.cpp`), which reads the entire image into
memory with `ReadFdToString` to relocate an AVB footer. With a 3.2 GB
rootfs that read fails on the host and fastboot dies **before sending
anything**:

```
fastboot: error: Failed reading from userdata
```

Sparse input takes a different path: `copy_avb_footer()` returns early
("skip copying ... due to sparse image") and libsparse streams the file,
with `-S 240M` re-sparsing to chunks under the unit's
`max-download-size` (0xf900000 = 240 MiB). So the rootfs must be
converted to Android sparse first, then flashed:

```
fastboot -S 240M flash userdata rootfs-sparse.img
```

## 2. Chunk type constants: verify against AOSP `sparse_format.h`

`system/core/libsparse/include/sparse/sparse_format.h`:

```
CHUNK_TYPE_RAW       0xCAC1
CHUNK_TYPE_FILL      0xCAC2
CHUNK_TYPE_DONT_CARE 0xCAC3
CHUNK_TYPE_CRC32     0xCAC4
```

An early local converter emitted zero-runs as `0xCAC2` believing it was
DONT_CARE; `0xCAC2` is FILL. fastboot rejected the file at import
(`Invalid sparse file format at fill block at <offset>`, pre-send),
because a FILL chunk must carry a 4-byte fill value and these chunks had
none. A self-written reader with the same wrong table had accepted the
file — self-validation with a shared table proves nothing.

## Verified procedure

1. Convert raw ext4 to Android sparse (RAW chunks for data, DONT_CARE
   `0xCAC3` chunks for zero runs, 4096-byte blocks, standard 28-byte
   sparse header + 12-byte chunk headers).
2. **Validate with the canonical tool, not a custom reader**:
   `simg2img` (Debian `android-sdk-libsparse-utils`, AOSP libsparse)
   must parse it, and the round-tripped output's sha256 must equal the
   original raw image's sha256. Only then is the sparse file a faithful
   encoding.
3. Record the sparse file's own sha256 and verify it at every transfer
   hop to the flashing host.
4. Flash with `fastboot -S 240M flash userdata <sparse>` and keep the
   full log. Expected shape: `Sending sparse 'userdata' N/5 ...` then
   `Writing 'userdata' OKAY` per chunk, total a few seconds over USB3.

Observed working result on the stallion unit: 5/5 chunks, all OKAY,
total 4.5 s.
