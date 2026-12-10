
unsigned int sub_19945(unsigned int a0, unsigned short *a1, char *a2, unsigned int a3, char a4, unsigned int a5, unsigned int a6, unsigned int a7)
{
    unsigned int v5;  // r2
    unsigned int v6;  // r3
    unsigned int v7;  // r3
    unsigned short *v8;  // r5
    unsigned int idx;  // r1
    unsigned int v10;  // r7
    unsigned short *v11;  // r1
    unsigned short v12;  // r1
    unsigned short v0;  // [bp-0x34]
    unsigned int v1;  // [bp-0x30]
    unsigned short *v2;  // [bp-0x2c], Other Possible Types: unsigned int
    unsigned short v3;  // [bp-0x2a]
    char *v4;  // [bp-0x8]

    v4 = &a4;
    wcsncpy(&v0, L"  ", 2);
    v1 = 35953;
    v2 = 0;
    v5 = *0x16a664;
    a1[3] = 240;
    a1[2] = v0 + 407;
    v6 = *a2 & 252;
    v7 = v6 + *0x16a664;
    a1[7] = v7;
    v2 = 402;
    v3 = 233;
    v8 = 0;
    while (1)
    {
        idx = v7 - v5;
        if (a0 == 0x100)
        {
            v10 = *(int *)(1181512 + idx * 4);
        }
        else if (a0 == 0x101)
        {
            v10 = *(int *)(1181484 + idx * 4);
        }
        else if (a0 != 258)
        {
            v10 = *(int *)(0x120700 + idx * 4);
        }
        else
        {
            v10 = *(int *)(1181476 + idx * 4);
        }
        v11 = *0x16a677;
        if (v11 || v7 != v5 + *a2)
            *a1 = 0xffff;
        else
            *a1 = 31;
        sub_191b5(*0x16a670, v10, &v0);
        sub_154e1(*0x16a670, a1, 2);
        v12 = a1[3];
        v8 = (char *)v8 + 1;
        v7 = a1[7] + 1;
        a1[7] = v7;
        a1[2] = v0 + v2 + 5;
        a1[3] = v12 + 40;
        v3 = v12 + 33;
        if (4 <= (unsigned short)v8)
            break;
        v5 = *0x16a664;
    }
    return v8 & 0xffff;
}
