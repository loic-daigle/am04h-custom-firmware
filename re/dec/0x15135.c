typedef struct st_15135_0 {
    unsigned short field_0;
    unsigned short field_2;
    short field_4;
    short field_6;
    unsigned short field_8;
    unsigned short field_a;
    unsigned short field_c;
    char padding_e[2];
    unsigned short field_10;
} st_15135_0;

typedef struct st_15135_1 {
    unsigned int field_0;
} st_15135_1;


unsigned int sub_15135(unsigned int a0, unsigned short *a1, st_15135_0 *a2, unsigned int a3)
{
    unsigned int v18;  // r2
    unsigned int v19;  // r4
    unsigned int v28;  // r10
    unsigned int v29;  // r3
    unsigned int v30;  // r3
    unsigned int v31;  // r0
    unsigned int iter;  // r1
    unsigned int node;  // r0
    unsigned int iter1;  // r2
    unsigned int v35;  // r3
    unsigned int idx;  // r12
    unsigned int idx1;  // r12
    unsigned int v20;  // r8
    unsigned int index;  // r12
    unsigned int idx2;  // r12
    unsigned int v40;  // r12
    unsigned int v21;  // r3
    unsigned int v22;  // r8
    unsigned int v23;  // r1
    unsigned int v24;  // r0
    unsigned int v25;  // r3
    unsigned int v26;  // r2
    unsigned int v27;  // r3
    char *v0;  // [bp-0x6c]
    unsigned int v1;  // [bp-0x68]
    unsigned int v2;  // [bp-0x64]
    unsigned int v3;  // [bp-0x60]
    unsigned int v4;  // [bp-0x5c]
    unsigned int v5;  // [bp-0x58]
    unsigned int v6;  // [bp-0x54]
    unsigned int v7;  // [bp-0x50]
    unsigned int v8;  // [bp-0x4c]
    unsigned int v9;  // [bp-0x48]
    unsigned int v10;  // [bp-0x44]
    char v11;  // [bp-0x3c]
    char v12;  // [bp-0x3b]
    char v13;  // [bp-0x3a]
    unsigned int v14;  // [bp-0x38]
    char v15;  // [bp-0x34]
    int v16;  // [bp-0x2c]
    char v17;  // [bp+0x0]

    v18 = a2->field_c;
    v19 = v17;
    if (!v18)
    {
        v20 = a0 - 32 & 0xffff;
        if (11 >= a0 - 47)
        {
            v21 = a2->field_2;
            a0 = v20;
            if (*(int *)1655240 && !(a0 = v20, v21))
            {
                v22 = (v19 ? *(int *)0x1941dc + (v20 + 0x1ffffff1) * 8 : *(int *)0x1941c8 + (v20 + 0x1ffffff1) * 8);
                sub_4628d(&v11, v22, 8);
                v9 = 0;
                v5 = *(int *)(v22 + 4);
                goto LABEL_151f5;
            }
        }
        else
        {
            v21 = a2->field_2;
            a0 = v20;
        }
    }
    else
    {
        v21 = a2->field_2;
    }
    if (sub_14a2d(*(int *)(*(int *)0x16a5a8 + (v18 + 46) * 4) + v21 * 12, &v15, 12, v21 * 3))
    {
        sub_266dd("Failed to read font header in resource_font_load()\r\n");
        return 0xffffffff;
    }
    else if (!sub_14a2d(v16 + a0 * 8, &v11, 8))
    {
        v9 = v12 * v13;
        v5 = sub_454fd(v9);
        if (!v5)
        {
            sub_266dd("Failed to allocate input_buffer in resource_font_load()\r\n");
            return 0xffffffff;
        }
        else if (sub_14a2d(v14 + v16, v5, v9, v16))
        {
            sub_45659(v5);
            sub_266dd("Failed to read font data in resource_font_load()\r\n");
            return 0xffffffff;
        }
    }
    else
    {
        sub_266dd("Failed to read font table in resource_font_load()\r\n");
        return 0xffffffff;
    }
LABEL_151f5:
    v7 = a2->field_8;
    v3 = v12;
    lr = v11;
    if (v19 || !v3)
    {
        v23 = lr;
    }
    else
    {
        do
        {
            v24 = v19 + a2->field_6;
            v19 += 1;
            if ((int)v24 > 0)
            {
                v23 = lr;
                if (a2->field_a - 1 <= (int)v24)
                    break;
            }
            v23 = lr;
        } while (v19 != v3);
    }
    v25 = a2->field_10;
    v4 = v25;
    if ((int)v3 > (int)v4)
    {
        v26 = a2->field_6;
        if (a2->field_a > (int)v26)
        {
            v27 = v13;
            v6 = v27;
            v10 = v7 * 2;
            v1 = v27 * v25;
            v8 = v10 + v7;
            v28 = 0;
            do
            {
                if (a3 != 1)
                {
                    v29 = a2->field_4;
                    v30 = (a3 ? v29 + v7 * v26 : (v29 & 0xfffe) + v7 * v26);
                }
                else
                {
                    v31 = a2->field_4;
                    v30 = (!(v26 & 1) ? v31 + (v8 * v26 >> 1) : v31 + v10 + (v8 * (v26 - 1) >> 1));
                }
                if (v23)
                {
                    iter = v30 + 7;
                    node = v30 + 6;
                    v2 = (char *)a1 + v30;
                    iter1 = 0;
                    v0 = v5 + v1;
                    while (1)
                    {
                        v35 = v0[iter1 >> sub_3];
                        if (v35)
                        {
                            if ((int)(v35 * 0x1000000) < 0)
                            {
                                if (a3 != 1)
                                {
                                    a1[iter1 + v30] = a2->field_0;
                                    if ((int)(v35 * 0x2000000) < 0)
                                    {
                                        idx = iter - 6;
                                        goto LABEL_1534f;
                                    }
                                    else if ((int)(v35 * 0x4000000) < 0)
                                    {
LABEL_1535b:
                                        idx1 = iter - 5;
                                        goto LABEL_1536d;
                                    }
                                }
                                else
                                {
                                    *(char *)(v2 + iter1) = 0xff;
                                    if ((int)(v35 * 0x2000000) < 0)
                                    {
                                        idx = iter - 6;
LABEL_153f3:
                                        *((char *)a1 + idx) = 0xff;
                                        if ((int)(v35 * 0x4000000) < 0)
                                        {
LABEL_153fb:
                                            idx1 = iter - 5;
LABEL_153ff:
                                            *((char *)a1 + idx1) = 0xff;
                                            if ((int)(v35 * 0x8000000) < 0)
                                            {
                                                index = iter - 4;
LABEL_1540b:
                                                *((char *)a1 + index) = 0xff;
                                                if ((int)(v35 * 0x10000000) < 0)
                                                {
                                                    idx2 = iter - sub_3;
LABEL_15419:
                                                    *((char *)a1 + idx2) = 0xff;
                                                    if ((int)(v35 * 0x20000000) < 0)
                                                    {
                                                        v40 = iter - 2;
LABEL_15425:
                                                        *((char *)a1 + v40) = 0xff;
                                                        if ((int)(v35 * 0x40000000) < 0)
                                                        {
LABEL_153c7:
                                                            *((char *)a1 + node) = 0xff;
                                                            if (v35 & 1)
                                                            {
LABEL_153cf:
                                                                iter1 += 8;
                                                                *((char *)a1 + iter) = 0xff;
                                                                node += 8;
                                                                iter += 8;
                                                                if (iter1 >= (unsigned int)lr)
                                                                    break;
                                                                else
                                                                    continue;
                                                            }
                                                        }
                                                        else
                                                        {
LABEL_1542d:
                                                            if (v35 & 1)
                                                            {
                                                                if (a3 == 1)
                                                                    goto LABEL_153cf;
LABEL_152f1:
                                                                a1[iter] = a2->field_0;
                                                                goto LABEL_152f7;
                                                            }
                                                        }
                                                        goto LABEL_152f7;
                                                    }
LABEL_153bf:
                                                    if ((int)(v35 * 0x40000000) >= 0)
                                                        goto LABEL_1542d;
                                                    if (a3 == 1)
                                                        goto LABEL_153c7;
LABEL_152e5:
                                                    a1[node] = a2->field_0;
                                                    if (v35 & 1)
                                                        goto LABEL_152f1;
                                                    goto LABEL_152f7;
                                                }
LABEL_152c9:
                                                if ((int)(v35 * 0x20000000) < 0)
                                                {
                                                    v40 = iter - 2;
                                                    if (a3 == 1)
                                                        goto LABEL_15425;
                                                    goto LABEL_152d7;
                                                }
                                                goto LABEL_153bf;
                                            }
LABEL_153a1:
                                            if ((int)(v35 * 0x10000000) < 0)
                                            {
                                                idx2 = iter - sub_3;
                                                if (a3 == 1)
                                                    goto LABEL_15419;
LABEL_153ad:
                                                a1[idx2] = a2->field_0;
                                                if ((int)(v35 * 0x20000000) < 0)
                                                {
                                                    v40 = iter - 2;
LABEL_152d7:
                                                    a1[v40] = a2->field_0;
                                                    if ((int)(v35 * 0x40000000) < 0)
                                                        goto LABEL_152e5;
                                                    goto LABEL_1542d;
                                                }
                                                goto LABEL_153bf;
                                            }
                                            goto LABEL_152c9;
                                        }
                                    }
                                    else if ((int)(v35 * 0x4000000) < 0)
                                    {
                                        goto LABEL_153fb;
                                    }
                                }
                            }
                            else
                            {
                                if ((int)(v35 * 0x2000000) < 0)
                                {
                                    idx = iter - 6;
                                    if (a3 == 1)
                                        goto LABEL_153f3;
LABEL_1534f:
                                    a1[idx] = a2->field_0;
                                    if ((int)(v35 * 0x4000000) < 0)
                                        goto LABEL_1535b;
                                }
                                else if ((int)(v35 * 0x4000000) < 0)
                                {
                                    idx1 = iter - 5;
                                    if (a3 == 1)
                                        goto LABEL_153ff;
LABEL_1536d:
                                    a1[idx1] = a2->field_0;
                                    if ((int)(v35 * 0x8000000) < 0)
                                    {
                                        index = iter - 4;
                                        goto LABEL_1538f;
                                    }
                                    goto LABEL_153a1;
                                }
                            }
                            if ((int)(v35 * 0x8000000) < 0)
                            {
                                index = iter - 4;
                                if (a3 == 1)
                                    goto LABEL_1540b;
LABEL_1538f:
                                a1[index] = a2->field_0;
                                if ((int)(v35 * 0x10000000) < 0)
                                {
                                    idx2 = iter - sub_3;
                                    goto LABEL_153ad;
                                }
                                goto LABEL_152c9;
                            }
                            goto LABEL_153a1;
                        }
                        else
                        {
LABEL_152f7:
                            iter1 += 8;
                            iter += 8;
                            node += 8;
                            if (iter1 >= (unsigned int)lr)
                                break;
                        }
                    }
                    v23 = lr;
                }
                v28 += 1;
                if ((int)v3 <= (int)(v4 + v28))
                    break;
                v26 = a2->field_6 + v28;
                v1 += v6;
            } while ((int)v26 < a2->field_a);
        }
    }
    a2->field_4 = (unsigned short)v23 + a2->field_4;
    if (v9)
        sub_45659(v5);
    return 0;
}
