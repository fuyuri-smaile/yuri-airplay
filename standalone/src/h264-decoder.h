#pragma once

#include <stddef.h>
#include <stdint.h>

#include <libavutil/frame.h>

struct h264_decoder;

struct h264_decoder *h264_decoder_create(void);
void h264_decoder_destroy(struct h264_decoder *dec);

/* Drop decoder state after a stream reset. */
void h264_decoder_reset(struct h264_decoder *dec);

/* Decode one Annex-B access unit. Returns the newest decoded picture as a
 * YUV420P or NV12 frame owned by the caller (av_frame_free), or NULL. */
AVFrame *h264_decoder_decode(struct h264_decoder *dec, const uint8_t *data,
			     size_t size);
