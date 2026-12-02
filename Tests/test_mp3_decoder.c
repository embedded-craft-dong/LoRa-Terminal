/* Host-only decoder checks: real MP3 fixtures plus malformed bounded inputs. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../Application/Services/src/app_mp3_decoder.c"

static unsigned random_state = 0x739134U;
static unsigned next_random(void)
{
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

static void malformed(void)
{
    uint8_t data[4096];
    app_mp3_frame_t f;
    unsigned trial, i;
    assert(app_mp3_decoder_decode(NULL, 1, &f) < 0);
    assert(app_mp3_decoder_decode(data, 65537, &f) < 0);
    assert(app_mp3_decoder_decode(data, 10, NULL) < 0);
    assert(app_mp3_decoder_decode(NULL, 0, &f) == 0 && !f.consumed_bytes);
    for (trial = 0; trial < 3000; ++trial)
    {
        unsigned n = next_random() % sizeof(data);
        int samples;
        for (i = 0; i < n; ++i) data[i] = (uint8_t)next_random();
        if (n > 4 && (trial & 1U)) { data[0] = 0xff; data[1] = 0xfb; }
        app_mp3_decoder_reset();
        samples = app_mp3_decoder_decode(data, n, &f);
        assert(samples >= -1 && samples <= 1152);
        assert(f.consumed_bytes <= n);
    }
    printf("malformed=3000 state=%u scratch=%u pcm=%u\n", (unsigned)sizeof(s_decoder),
           (unsigned)sizeof(mp3dec_scratch_t), (unsigned)sizeof(s_pcm));
}

int main(int argc, char **argv)
{
    FILE *in, *out;
    uint8_t data[4096];
    unsigned bytes = 0, count = 0, rate = 0, channels = 0, decoded = 0, consumed = 0;
    unsigned min_bitrate = 9999, max_bitrate = 0;
    int eof = 0;
    if (argc == 1) { malformed(); return 0; }
    assert(argc == 3);
    in = fopen(argv[1], "rb"); out = fopen(argv[2], "wb");
    assert(in && out);
    memset(app_mp3_decoder_record_buffer(), 0xA5, APP_MP3_RECORD_SAMPLES * sizeof(int16_t)); /* 模拟录音写满整个复用区后再开始真实MP3解码。 */
    app_mp3_decoder_reset();
    while (!eof || bytes)
    {
        app_mp3_frame_t f;
        unsigned got;
        int samples;
        if (!eof && bytes < sizeof(data))
        {
            got = (unsigned)fread(data + bytes, 1, sizeof(data) - bytes, in);
            bytes += got;
            eof = feof(in);
        }
        if (bytes < 4) break;
        samples = app_mp3_decoder_decode(data, bytes, &f);
        assert(samples >= 0 && f.consumed_bytes <= bytes);
        if (samples)
        {
            assert(f.channels == 1 || f.channels == 2);
            if (rate) assert(rate == f.sample_rate && channels == f.channels);
            rate = f.sample_rate; channels = f.channels; decoded += (unsigned)samples; ++count;
            if (f.bitrate_kbps < min_bitrate) min_bitrate = f.bitrate_kbps;
            if (f.bitrate_kbps > max_bitrate) max_bitrate = f.bitrate_kbps;
            assert(fwrite(app_mp3_decoder_pcm(), sizeof(int16_t), samples * channels, out) == samples * channels);
        }
        if (!f.consumed_bytes) break;
        consumed += f.consumed_bytes;
        bytes -= f.consumed_bytes;
        memmove(data, data + f.consumed_bytes, bytes);
    }
    fclose(in); fclose(out);
    printf("{\"frames\":%u,\"rate\":%u,\"channels\":%u,\"samples\":%u,\"consumed\":%u,\"min_kbps\":%u,\"max_kbps\":%u}\n",
           count, rate, channels, decoded, consumed, min_bitrate, max_bitrate);
    return 0;
}
