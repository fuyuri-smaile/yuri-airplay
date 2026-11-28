/*
 * H.264 decoder for the standalone receiver. Unlike the plugin's decoder it
 * hands out planar YUV frames so the renderer can upload them straight to a
 * GPU texture without a CPU-side RGBA conversion.
 */

#include "h264-decoder.h"
#include "log.h"

#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>

#include <limits.h>
#include <stdbool.h>
#include <stdlib.h>

#define MAX_VIDEO_DIMENSION 8192

struct h264_decoder {
	AVCodecContext *ctx;
	AVPacket *pkt;
	AVFrame *frame;

	/* Fallback for decoders that output something other than 4:2:0 */
	struct SwsContext *sws;
	int err_count;
};

struct h264_decoder *h264_decoder_create(void)
{
	struct h264_decoder *dec = calloc(1, sizeof(*dec));
	if (!dec)
		return NULL;

	const AVCodec *codec = avcodec_find_decoder(AV_CODEC_ID_H264);
	if (!codec) {
		blog(LOG_ERROR, "[video] no H.264 decoder available");
		free(dec);
		return NULL;
	}

	dec->ctx = avcodec_alloc_context3(codec);
	dec->pkt = av_packet_alloc();
	dec->frame = av_frame_alloc();
	if (!dec->ctx || !dec->pkt || !dec->frame) {
		h264_decoder_destroy(dec);
		return NULL;
	}

	/* Slice threads add no latency, frame threads would add a frame per
	 * thread. */
	dec->ctx->thread_type = FF_THREAD_SLICE;
	dec->ctx->thread_count = 0;
	dec->ctx->flags |= AV_CODEC_FLAG_LOW_DELAY;
	dec->ctx->flags2 |= AV_CODEC_FLAG2_FAST;

	if (avcodec_open2(dec->ctx, codec, NULL) < 0) {
		blog(LOG_ERROR, "[video] failed to open H.264 decoder");
		h264_decoder_destroy(dec);
		return NULL;
	}

	blog(LOG_INFO, "[video] decoder: %s", codec->name);
	return dec;
}

void h264_decoder_destroy(struct h264_decoder *dec)
{
	if (!dec)
		return;
	sws_freeContext(dec->sws);
	av_frame_free(&dec->frame);
	av_packet_free(&dec->pkt);
	avcodec_free_context(&dec->ctx);
	free(dec);
}

void h264_decoder_reset(struct h264_decoder *dec)
{
	if (dec && dec->ctx)
		avcodec_flush_buffers(dec->ctx);
}

static bool is_direct_format(int format)
{
	return format == AV_PIX_FMT_YUV420P || format == AV_PIX_FMT_YUVJ420P ||
	       format == AV_PIX_FMT_NV12;
}

static AVFrame *convert_to_yuv420p(struct h264_decoder *dec, const AVFrame *src)
{
	AVFrame *dst = av_frame_alloc();
	if (!dst)
		return NULL;

	dst->format = AV_PIX_FMT_YUV420P;
	dst->width = src->width;
	dst->height = src->height;
	if (av_frame_get_buffer(dst, 32) < 0) {
		av_frame_free(&dst);
		return NULL;
	}
	av_frame_copy_props(dst, src);

	dec->sws = sws_getCachedContext(dec->sws, src->width, src->height,
					(enum AVPixelFormat)src->format,
					src->width, src->height,
					AV_PIX_FMT_YUV420P, SWS_BILINEAR, NULL,
					NULL, NULL);
	if (!dec->sws ||
	    sws_scale(dec->sws, (const uint8_t *const *)src->data,
		      src->linesize, 0, src->height, dst->data,
		      dst->linesize) <= 0) {
		av_frame_free(&dst);
		return NULL;
	}
	return dst;
}

static void log_error(struct h264_decoder *dec, const char *what, int err)
{
	if (dec->err_count >= 10)
		return;
	dec->err_count++;
	char buf[64] = {0};
	av_strerror(err, buf, sizeof(buf));
	blog(LOG_WARNING, "[video] %s: %s", what, buf);
}

AVFrame *h264_decoder_decode(struct h264_decoder *dec, const uint8_t *data,
			     size_t size)
{
	if (!dec || !data || !size || size > INT_MAX)
		return NULL;

	/* Not ref-counted: send_packet copies it into a padded buffer. */
	dec->pkt->data = (uint8_t *)data;
	dec->pkt->size = (int)size;

	int ret = avcodec_send_packet(dec->ctx, dec->pkt);
	if (ret < 0 && ret != AVERROR(EAGAIN)) {
		log_error(dec, "send_packet", ret);
		return NULL;
	}

	/* Keep only the newest picture; older ones are already late. */
	AVFrame *latest = NULL;
	while ((ret = avcodec_receive_frame(dec->ctx, dec->frame)) == 0) {
		if (!latest)
			latest = av_frame_alloc();
		if (!latest) {
			av_frame_unref(dec->frame);
			break;
		}
		av_frame_unref(latest);
		av_frame_move_ref(latest, dec->frame);
	}
	if (ret < 0 && ret != AVERROR(EAGAIN) && ret != AVERROR_EOF)
		log_error(dec, "receive_frame", ret);

	if (!latest)
		return NULL;

	if (latest->width <= 0 || latest->height <= 0 ||
	    latest->width > MAX_VIDEO_DIMENSION ||
	    latest->height > MAX_VIDEO_DIMENSION) {
		av_frame_free(&latest);
		return NULL;
	}

	if (is_direct_format(latest->format))
		return latest;

	AVFrame *converted = convert_to_yuv420p(dec, latest);
	av_frame_free(&latest);
	return converted;
}
