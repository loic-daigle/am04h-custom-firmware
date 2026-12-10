typedef struct st_45e59_1 {
    char padding_0[1];
    char field_1;
} st_45e59_1;

typedef struct st_45e59_0 {
    char padding_0[2];
    char field_2;
    char field_3;
    char padding_4[35];
    char field_27;
    char field_28;
    char padding_29[2];
    char field_2b;
    char field_2c;
    char padding_2d[2];
    char field_2f;
    char padding_30[208];
    char field_100;
    char padding_101[14];
    char field_10f;
    char field_110;
} st_45e59_0;

extern unsigned int g_1769ec;
extern unsigned short g_194a90;
extern unsigned int g_194a94;
extern unsigned int g_194a98;
extern unsigned int g_194a9c;
extern unsigned int g_194ca0;
extern unsigned short g_194ca4;

int sub_45e59(void)
{
    st_45e59_0 *v0;  // r5
    unsigned int v1;  // r4
    unsigned int v10;  // r2
    unsigned int v11;  // r4
    char *v12;  // r7
    char *k;  // r0
    char *v14;  // r0
    unsigned int v15;  // r0
    unsigned int v16;  // r4
    unsigned int v17;  // r4
    unsigned int v18;  // r4
    unsigned int v19;  // r1
    char *i;  // r2
    unsigned int v20;  // r0
    unsigned int v21;  // r3
    unsigned int v22;  // r0
    unsigned int v23;  // r11
    unsigned int v24;  // r3
    unsigned int l;  // r9
    unsigned int v26;  // r9
    unsigned int m;  // r12
    unsigned int v28;  // r11
    char *v29;  // r10
    unsigned int v3;  // r4
    st_45e59_1 *i0;  // r3
    char *v31;  // r2
    st_45e59_1 *v32;  // r3
    char *v33;  // r2
    unsigned int v34;  // r2
    st_45e59_1 *i1;  // r1
    unsigned int v36;  // r4
    st_45e59_1 *v37;  // r1
    unsigned int n;  // r3
    unsigned int v39;  // r3
    char *v4;  // r2
    unsigned int v5;  // r0
    unsigned int v6;  // r1
    char *j;  // r2
    char *v8;  // r6
    char *v9;  // r2

    v0 = sub_45591(2112, 16);
    sub_458c9(0x140000, v0);
    v1 = sub_46221(v0, "GPNV", 4);
    if (!v1)
    {
        sub_458c9(0x140100, &v0->field_100);
        i = &v0->field_10f;
        v3 = v1;
        do
        {
            v4 = i + 1;
            v3 |= i[1] << ((char)v1 & 31) & (int)((v1 & 0xff) - 32) >> 31;
            v1 += 8;
            i = v4;
        } while (i != &v0[1].field_2);
        g_194a98 = v3;
        sub_458c9((v3 + 0xa00) * 0x200, v0);
        v5 = sub_46221(v0, "GPAP", 4);
        if (!v5)
        {
            v6 = 0;
            j = &v0->field_27;
            v8 = &v0->field_2b;
            do
            {
                v9 = j + 1;
                v6 |= j[1] << ((char)v5 & 31) & (int)((v5 & 0xff) - 32) >> 31;
                v5 += 8;
                j = v9;
            } while (j != v8);
            v10 = 0;
            g_194a9c = v6;
            v11 = 0;
            v12 = &v0->field_2f;
            k = v8;
            do
            {
                v14 = k + 1;
                v11 |= k[1] << ((char)v10 & 31) & (int)((v10 & 0xff) - 32) >> 31;
                v10 += 8;
                k = v14;
            } while (k != v12);
            v15 = v6 + g_194a98;
            g_194a9c = v15;
            g_194a94 = v11;
            v16 = 0;
            while (1)
            {
                v17 = v16 + 0x100;
                sub_458c9(v16 + (v15 + 0xa00) * 0x200, &v0->padding_0[v16]);
                if (v17 == 0x400)
                    break;
                v15 = g_194a9c;
                v16 = v17;
            }
            v18 = sub_46221(v0, 0xaec6c, 2);
            if (v18)
            {
                sub_45659(v0);
                return sub_3;
            }
            v19 = *(char *)(v0 + sub_3);
            v20 = g_1769ec;
            v21 = v0->field_2 | v19 * 0x100;
            g_194a90 = v21;
            g_194ca4 = v21;
            if (v20)
            {
                sub_45659(v20, v19, 1657488, v21);
                v21 = g_194ca4;
                g_1769ec = v18;
            }
            v22 = sub_45591((v21 + 1) * 32, 16);
            lr = g_194ca4;
            v23 = (g_194ca4 * 23 + sub_3 >> 8) + 1 & 0xffff;
            g_1769ec = v22;
            if (v23 > 4)
            {
                v24 = 0;
                l = 0;
                do
                {
                    v26 = l + 1 & 0xffff;
                    sub_458c9(v24 * 0x100 + g_194a9c * 0x200 + 0x140400, (char *)v0 + 0x100 * l + 0x400);
                    v24 = v26;
                    l = v26;
                } while ((int)l < (int)(v23 - 4));
                lr = g_194ca4;
                v22 = g_1769ec;
            }
            m = 0;
            do
            {
                v28 = v18 * 24;
                v29 = v22 + m * 32;
                i0 = &v0->padding_4[19 + v28];
                v31 = v29 - 1;
                do
                {
                    v32 = &i0->field_1;
                    v33 = v31 + 1;
                    v31[1] = i0->field_1;
                    i0 = v32;
                    v31 = v33;
                } while (i0 != &v0->padding_0[v28 + 42]);
                v34 = 0;
                i1 = &v8[v28];
                v36 = 0;
                do
                {
                    v37 = &i1->field_1;
                    v36 |= i1->field_1 << ((char)v34 & 31) & (int)((v34 & 0xff) - 32) >> 31;
                    v34 += 8;
                    i1 = v37;
                } while (i1 != &v12[v28]);
                m = m + 1 & 0xffff;
                *(unsigned int *)&v29[20] = v36;
                v18 = m;
            } while ((int)m <= lr);
            g_194ca0 = g_194a94;
            lr = lr - 1;
            n = 0;
            if (lr > 0)
            {
                do
                {
                    v39 = n + 1;
                    n = v39 & 0xffff;
                    *(int *)(v39 * 32 - 32 + v22 + 28) = *(int *)(v39 * 32 + v22 + 20) - *(int *)(v39 * 32 - 32 + v22 + 20);
                } while ((int)n < lr);
                n *= 32;
            }
            *(unsigned int *)(n + v22 + 28) = g_194a94 - *(int *)(n + v22 + 20);
            sub_45659(v0);
            return 0;
        }
    }
    sub_45659(v0);
    return 2;
}
