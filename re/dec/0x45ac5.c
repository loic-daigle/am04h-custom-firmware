typedef struct st_45ac5_0 {
    char padding_0[24];
    unsigned int field_18;
    unsigned int field_1c;
} st_45ac5_0;


int sub_45ac5(unsigned int a0, char *a1, unsigned int a2)
{
    char *v0;  // r4
    unsigned int v1;  // r7
    unsigned int v10;  // r9
    char *v11;  // r4
    char *v12;  // r2
    char *i;  // r4
    char *v14;  // r2
    char *v15;  // r4
    st_45ac5_0 *v2;  // r5
    st_45ac5_0 *v29;  // r5
    unsigned int v3;  // r1
    unsigned int v4;  // r12
    unsigned int v5;  // r2
    unsigned int v6;  // r9
    unsigned int v7;  // r8
    unsigned int v8;  // r10
    unsigned int v9;  // r0

    v0 = a1;
    v1 = a2;
    if (-a1 * 0x40000000 || a2 < 0x200)
        return sub_45a89();
    v2 = a0 * 32;
    v2 = &v2->padding_0[*(int *)0x1769ec];
    v3 = v2->field_18;
    v4 = v1 + v3;
    v5 = v2->field_1c * 0x200;
    if (v4 > v5)
    {
        v1 = v5 + v1 - v4;
        if (0 >= (int)v1)
            return 1;
    }
    v6 = v3 & 0x1ff;
    if (!(-v6 * 0x40000000))
    {
        v7 = v3 >> 9;
        if (!v6)
        {
            v8 = v1 >> 9;
            if (v1 > 0x1ff)
                v9 = sub_45971(v2, v7, v0, v8 & 0xffff);
            v10 = v1 & 0x1ff;
            if (v10)
            {
                v11 = &v0[0x200 * v8];
                v12 = 0x194aa0;
                v9 = sub_45971(&v2->padding_0[*(int *)0x1769ec], v8 + v7, 1657504, 1);
                i = v11;
                do
                {
                    v14 = v12 + 1;
                    v15 = i + 1;
                    *i = *v12;
                    i = v15;
                    v12 = v14;
                } while (i != &v11[v10]);
            }
            if (v9)
                return v9;
            v29 = &v2->padding_0[*(int *)0x1769ec];
            v29->field_18 = v29->field_18 + v1;
            return v9;
        }
        if (!1)
            goto LABEL_0x45b5b;
        sub_45971();
    }
    return sub_45a89();
}
