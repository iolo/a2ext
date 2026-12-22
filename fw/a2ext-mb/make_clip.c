// Host tool for the pad test. Bake the v23 reference into the UF2.
#include "mb_core.h"
#include "speech_check.h"
#include <stdio.h>
uint64_t host_time;
mb_speech_check_t mb_speech_check;

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    FILE *out = fopen(argv[1], "w");
    if (!out) return 1;
    mb_start_replay(&mb_speech_check);
    mb_speech_check.lead_frames = 0;
    int16_t pcm[2];
    unsigned n = 0;
    fprintf(out, "static const int16_t clip[] = {\n");
    while (mb_replay_block(&mb_speech_check, pcm, 1)) {
        fprintf(out, "%d,", pcm[0]);
        if (++n % 16 == 0) fputc('\n', out);
    }
    fprintf(out, "};\n");
    return fclose(out) != 0 || n != 52980;
}
