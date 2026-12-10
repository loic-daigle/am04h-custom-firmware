typedef struct st_14a59_0 {
    unsigned int field_0;
} st_14a59_0;


int sub_14a59(unsigned int a0, unsigned int a1)
{
    int v2;  // r0
    int v3;  // r0
    int v4;  // r5
    char v0;  // [bp-0x20], Other Possible Types: unsigned short
    int v1;  // [bp-0x1c]

    v2 = sub_14a2d(*(int *)(*(int *)0x16a5a8 + (a0 + 26) * 4) + a1 * 8, &v0, 8, *0x16a5a8);
    if (v2)
    {
        sub_266dd("Failed to read string header in resource_string_load()\r\n");
        return 0;
    }
    v3 = *(char *)(a0 + *(int *)0x16a5a8 + 38) * v0;
    if (!v3)
        return v3;
    v4 = sub_454fd(v3);
    if (!v4)
    {
        sub_266dd("fail to allocate buffer size %d in resource_string_load\r\n", v3);
        return v4;
    }
    else if (!sub_14a2d(v1, v4, v3))
    {
        return v4;
    }
    else
    {
        sub_45659(v4);
        sub_266dd("Failed to read string data in resource_string_load()\r\n");
        return v2;
    }
}
