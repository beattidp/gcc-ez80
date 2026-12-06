/* 24-bit (PSImode) and 64-bit (DImode) bit-manipulation helpers for eZ80.  */

int
__ffspsi2 (int x)
{
  unsigned int u = (unsigned int) x & 0xffffffU;
  int pos;
  if (u == 0)
    return 0;
  pos = 1;
  while ((u & 1U) == 0)
    {
      u >>= 1;
      pos++;
    }
  return pos;
}

int
__clzpsi2 (unsigned int x)
{
  unsigned int u = x & 0xffffffU;
  int n = 0;
  if (u == 0)
    return 24;
  while ((u & 0x800000U) == 0)
    {
      u <<= 1;
      n++;
    }
  return n;
}

int
__ctzpsi2 (unsigned int x)
{
  unsigned int u = x & 0xffffffU;
  int n = 0;
  if (u == 0)
    return 24;
  while ((u & 1U) == 0)
    {
      u >>= 1;
      n++;
    }
  return n;
}

int
__popcountpsi2 (unsigned int x)
{
  unsigned int u = x & 0xffffffU;
  int n = 0;
  while (u != 0)
    {
      u &= u - 1U;
      n++;
    }
  return n;
}

int
__paritypsi2 (unsigned int x)
{
  return __popcountpsi2 (x) & 1;
}

unsigned long long
__bswapdi2 (unsigned long long x)
{
  union
  {
    unsigned long long v;
    unsigned char b[8];
  } src, dst;
  src.v = x;
  dst.b[0] = src.b[7];
  dst.b[1] = src.b[6];
  dst.b[2] = src.b[5];
  dst.b[3] = src.b[4];
  dst.b[4] = src.b[3];
  dst.b[5] = src.b[2];
  dst.b[6] = src.b[1];
  dst.b[7] = src.b[0];
  return dst.v;
}
