#include <stdio.h>
#include "../types/actor_stats.h"
int main(void)
{
    AttrSegment s = {0};
    unsigned bad = 0, k;
    float v;
    for (k = 0; k < 100000; k++) {
        s.cur_key = k * 2654435761u;
        v = (float)k * 0.37f;
        attr_seg_encode_cur(&s, v);
        if (attr_seg_decode_cur(&s) != v) bad++;
    }
    printf("roundtrip mismatches: %u\n", bad);
    return 0;
}
