#!/usr/bin/env python3
"""Exact IAR Embedded Workbench LZ77 codec matching __iar_lz77_init_single3 (0x0801AE24)."""

from __future__ import annotations


def decompress(src: bytes) -> bytes:
    """Decompress an IAR LZ77 payload matching AD21 routine 0x0801AE24."""
    out = bytearray()
    i = 0
    n = len(src)
    while i < n:
        tok = src[i]
        i += 1
        lit = tok & 0x03
        if lit == 0:
            if i >= n:
                raise ValueError(f"Truncated IAR LZ77 extended literal count at offset {i:#x}")
            lit = src[i] + 3
            i += 1
        mlen = tok >> 4
        if mlen == 0x0F:
            if i >= n:
                raise ValueError(f"Truncated IAR LZ77 extended match count at offset {i:#x}")
            mlen += src[i]
            i += 1
        lit_bytes = lit - 1
        if lit_bytes > 0:
            end = i + lit_bytes
            if end > n:
                raise ValueError(f"Truncated IAR LZ77 literal run at offset {i:#x}")
            out.extend(src[i:end])
            i = end
        if mlen != 0:
            if i >= n:
                raise ValueError(f"Truncated IAR LZ77 match offset at {i:#x}")
            off_lo = src[i]
            i += 1
            off_hi = (tok >> 2) & 0x03
            if off_hi == 0x03:
                if i >= n:
                    raise ValueError(f"Truncated IAR LZ77 extended offset at {i:#x}")
                off_hi = src[i]
                i += 1
            dist = off_lo + (off_hi << 8)
            copy_len = mlen + 2
            if dist == 0 or dist > len(out):
                raise ValueError(f"Invalid IAR LZ77 backreference dist={dist} at out={len(out)}")
            pos = len(out) - dist
            for _ in range(copy_len):
                out.append(out[pos])
                pos += 1
    return bytes(out)


def _emit_token_and_literals(
    out: bytearray,
    lit_chunk: bytes,
    mlen_field: int,
    dist: int,
) -> None:
    """Emit one IAR LZ77 record encoding `lit_chunk` (len >= 0) followed by optional match."""
    lit_val = len(lit_chunk) + 1  # Decoder copies (lit_val - 1) literal bytes
    if lit_val <= 3:
        lit_bits = lit_val
        lit_ext: int | None = None
    else:
        if lit_val > 258:
            raise ValueError(f"Literal chunk too large ({len(lit_chunk)} > 257)")
        lit_bits = 0
        lit_ext = lit_val - 3

    if mlen_field == 0:
        mlen_bits = 0
        mlen_ext: int | None = None
        off_hi_bits = 0
        off_lo_byte: int | None = None
        off_hi_ext: int | None = None
    else:
        if not (1 <= mlen_field <= 270):
            raise ValueError(f"Bad mlen_field {mlen_field}")
        if not (1 <= dist <= 0xFFFF):
            raise ValueError(f"Bad dist {dist}")
        if mlen_field < 0x0F:
            mlen_bits = mlen_field
            mlen_ext = None
        else:
            mlen_bits = 0x0F
            mlen_ext = mlen_field - 0x0F

        off_lo_byte = dist & 0xFF
        off_hi = (dist >> 8) & 0xFF
        if off_hi < 3:
            off_hi_bits = off_hi
            off_hi_ext = None
        else:
            off_hi_bits = 3
            off_hi_ext = off_hi

    tok = (mlen_bits << 4) | (off_hi_bits << 2) | lit_bits
    out.append(tok)
    if lit_ext is not None:
        out.append(lit_ext)
    if mlen_ext is not None:
        out.append(mlen_ext)
    out.extend(lit_chunk)
    if off_lo_byte is not None:
        out.append(off_lo_byte)
        if off_hi_ext is not None:
            out.append(off_hi_ext)


def compress(
    raw: bytes,
    stock_raw: bytes | None = None,
    stock_lz77: bytes | None = None,
) -> bytes:
    """Compress `raw` into an IAR __iar_lz77_init_single3 payload.

    When `raw` matches `stock_raw`, returns the verified `stock_lz77` blob verbatim so
    unmodified firmware rebuilds remain 100% bit-exact.
    """
    if stock_raw is not None and stock_lz77 is not None and raw == stock_raw:
        if decompress(stock_lz77) != raw:
            raise AssertionError("Stock LZ77 reference does not round-trip to stock_raw")
        return stock_lz77

    out = bytearray()
    n = len(raw)
    i = 0
    lit_buf = bytearray()

    def flush_literals(final: bool = False) -> None:
        nonlocal lit_buf
        while len(lit_buf) > 257 or (final and len(lit_buf) > 0):
            chunk_len = min(len(lit_buf), 257)
            _emit_token_and_literals(out, bytes(lit_buf[:chunk_len]), 0, 0)
            del lit_buf[:chunk_len]

    while i < n:
        # Search best backreference in reachable window (dist up to 0x7FFF, len up to 272)
        best_len = 0
        best_dist = 0
        max_match = min(272, n - i)
        if max_match >= 3 and i > 0:
            win_start = max(0, i - 0x7FFF)
            # Hash/prefix scan using 3-byte prefix search from most recent position
            target3 = raw[i : i + 3]
            pos = raw.rfind(target3, win_start, i)
            checked = 0
            while pos != -1 and checked < 128:
                dist = i - pos
                # Extend match length (supports overlapping RLE copies just like decoder)
                ml = 3
                while ml < max_match and raw[pos + (ml % dist)] == raw[i + ml]:
                    ml += 1
                if ml > best_len or (ml == best_len and dist < best_dist):
                    best_len = ml
                    best_dist = dist
                    if best_len == max_match:
                        break
                checked += 1
                pos = raw.rfind(target3, win_start, pos)

        if best_len >= 3:
            flush_literals(final=False)
            # Note: if len(lit_buf) <= 257, attach it directly to this match record.
            _emit_token_and_literals(out, bytes(lit_buf), best_len - 2, best_dist)
            lit_buf.clear()
            i += best_len
        else:
            lit_buf.append(raw[i])
            i += 1
            if len(lit_buf) == 257 and i < n:
                flush_literals(final=False)

    flush_literals(final=True)
    result = bytes(out)
    if decompress(result) != raw:
        raise AssertionError("IAR LZ77 round-trip verification failed")
    return result
