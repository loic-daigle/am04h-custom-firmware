
unsigned int sub_6c91(unsigned int *a0)
{
    unsigned int *v0;  // r4
    unsigned int v1;  // cpsr
    unsigned int v2;  // r5
    unsigned int *i;  // r3
    unsigned int v4;  // r3

    v0 = a0;
    if (!(v1 & 0x1ff))
        sub_46bc9();
    v2 = *v0;
    if (v2)
    {
        i = v0;
        do
        {
            v4 = i + 1;
            *(unsigned int *)(v4 - 4) = i[1];
            i = v4;
        } while (i != v0 + 4);
        v0[4] = 0;
        if (v1 & 0x1ff)
            return v2;
    }
    else if (v1 & 0x1ff)
    {
        return v2;
    }
    sub_46c0d();
    return v2;
}
