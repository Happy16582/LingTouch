#pragma once
#include "lingtouch.h"
#include <cstdio>
#include <new>
#include <vector>

/** Sole presenter writes under its control guard; captures only read under it. */
struct FrameCopyCache {
    std::vector<uint8_t> pixels;
    ling_frame_info frame = LING_INIT(ling_frame_info);

    static bool valid(const ling_frame_info &f) {
        return f.size >= sizeof(f) && f.version == 1 && f.width && f.width <= 4096 &&
               f.height && f.height <= 4096 && f.format == 1 && f.sequence &&
               uint64_t(f.stride) >= uint64_t(f.width) * 4 && f.bytes &&
               f.bytes == uint64_t(f.stride) * f.height && f.bytes <= LING_FRAME_CAPACITY;
    }
    template<class Invalidated> void invalidate(Invalidated invalidated) {
        frame = ling_frame_info LING_INIT(ling_frame_info);
        invalidated();
    }
    /** Query reports metadata only. Neither query nor a failed copy advances since. */
    template<class Query, class Copy, class Invalidated>
    ling_status latest(uint64_t &since, ling_error &error, Query query, Copy copy, Invalidated invalidated) {
        auto fail = [&](const char *message) {
            invalidate(invalidated);
            error.code = LING_ENGINE;
            std::snprintf(error.message, sizeof(error.message), "%s", message);
            return LING_ENGINE;
        };
        for (unsigned attempt = 0; attempt < 3; ++attempt) {
            ling_frame_info metadata = LING_INIT(ling_frame_info);
            const auto described = query(since, metadata, error);
            if (described != LING_OK) return described;
            if (!valid(metadata) || metadata.sequence <= since)
                return fail("Invalid published guest frame metadata");
            if (metadata.bytes > pixels.size()) {
                // Capture may not observe old dimensions against changed storage,
                // including when allocation or the following copy fails.
                invalidate(invalidated);
                try {
                    // resize() may retain geometric capacity beyond the actual
                    // validated requirement. Fresh construction avoids that
                    // growth policy; old storage is released after the swap.
                    std::vector<uint8_t> replacement(size_t(metadata.bytes));
                    if (replacement.capacity() > metadata.bytes)
                        return fail("Guest frame cache allocation exceeded its size bound");
                    pixels.swap(replacement);
                }
                catch (const std::bad_alloc &) { return fail("Cannot allocate guest frame cache"); }
            }
            ling_frame_info copied = LING_INIT(ling_frame_info);
            uint64_t next = since;
            const auto status = copy(pixels.data(), pixels.size(), next, copied, error);
            if (status == LING_OK) {
                if (!valid(copied) || copied.bytes > pixels.size() || next != copied.sequence || next <= since)
                    return fail("Invalid copied guest frame metadata");
                frame = copied;
                since = next;
                return LING_OK;
            }
            if (status == LING_AGAIN) return status; // No bytes copied; keep a still-valid cache.
            invalidate(invalidated);
            if (status != LING_INVALID || attempt == 2) return status;
            // Existing copy_frame reports BUFFER_SMALL as LING_INVALID. Re-query
            // bounded metadata rather than parsing its error text or trusting a
            // metadata generation while engine dimensions change independently.
        }
        return LING_AGAIN;
    }
};
