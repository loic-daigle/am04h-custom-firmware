typedef struct st_191b5_0 {
    unsigned short field_0;
    unsigned short field_2;
    unsigned int field_4;
    unsigned short field_8;
    unsigned short field_a;
} st_191b5_0;


void sub_191b5(unsigned int a0, unsigned short *a1, st_191b5_0 *a2, unsigned int a3)
{
    unsigned int v0;  // r2
    unsigned int v1;  // r7
    unsigned int v2;  // r6
    unsigned int v3;  // r11
    unsigned int v4;  // r1
    unsigned short *iter;  // r4
    unsigned int v6;  // r2
    unsigned int v7;  // r6
    unsigned int v8;  // r0

    v0 = a2->field_2;
    if (!v0)
        return;
    v1 = 0;
    v2 = a2->field_0;
    v3 = 0;
    do
    {
        v3 = a2->field_8 + (a2->field_a + v3) * 0x400;
        if (v2)
        {
            v4 = a2->field_4;
            iter = a0 + v3 * 2;
            v6 = 0;
            v7 = v2;
            do
            {
                if (a3)
                    v1 = v6 + v2 * v3;
                v8 = a1[v1];
                if (v8 == v4 || 0x95fff < v6 + v3)
                    continue;
                if (a3 != sub_3)
                {
                    if (a3 == 2 && v8 == 0xffff)
                    {
                        *iter = 31;
                        v7 = a2->field_0;
                        continue;
                    }
                    goto LABEL_1920f;
                }
                else if (v8 != 0xffff)
                {
LABEL_1920f:
                    *iter = v8;
                    v7 = a2->field_0;
                    continue;
                }
                else
                {
                    *iter = 34750;
                    v7 = a2->field_0;
                }
            } while ((v6 += 1, iter += 1, v6 < v7));
            v0 = a2->field_2;
            v2 = v7;
        }
        v3 += 1;
    } while (v3 < v0);
    return;
}
