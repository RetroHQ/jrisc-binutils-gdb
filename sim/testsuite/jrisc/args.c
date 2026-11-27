/* Varargs and arguments split between registers and the stack.
   The code is linked into DRAM, as it is too big for local RAM without
   overlays.
# mach: gpu dsp
# cc(gpu): -O2 -Wl,-Ttext=0x4000
# cc(dsp): -O2 -mdsp -Wl,-Ttext=0x4000
# sim: --allow-dram-execution
*/
#include <stdarg.h>
#define CONSOLE (*(volatile unsigned int *) 0xf0fff0)
static void put (const char *s) { while (*s) CONSOLE = *s++; }
void *memcpy (void *d, const void *s, unsigned long n)
{ char *dp = d; const char *sp = s; while (n--) *dp++ = *sp++; return d; }
#define NI __attribute__((noinline))
NI int s1 (int n, ...) { va_list ap; int s = 0; va_start (ap, n); while (n--) s += va_arg (ap, int); va_end (ap); return s; }
NI long long s2 (int n, ...) { va_list ap; long long s = 0; va_start (ap, n); while (n--) s += va_arg (ap, long long); va_end (ap); return s; }
NI int s3 (int a, int b, int c, int d, int e, int f, int g, ...) { va_list ap; va_start (ap, g); int s = a+b+c+d+e+f+g + va_arg (ap, int) * 100; va_end (ap); return s; }
NI int s4 (int a, int b, int c, int d, int e, long long f, ...) { va_list ap; va_start (ap, f); int s = a+b+c+d+e+(int)(f>>32)+(int)f + va_arg (ap, int) * 100; va_end (ap); return s; }
struct big { int v[7]; char c; };
NI int ub (struct big b, int k) { return b.v[6] + b.c + k; }
NI int ub2 (int x, struct big b, int k) { return x + b.v[0] + b.v[6] + b.c + k; }
struct big gb = { {1,3,6,9,12,15,18}, 3 };
int main (void)
{
  int bad = 0;
  if (s1 (8, 1, 2, 3, 4, 5, 6, 7, 8) != 36) bad |= 1;
  if (s2 (3, 1LL, 0x100000000LL, -2LL) != 0xffffffffLL) bad |= 2;
  if (s3 (1, 2, 3, 4, 5, 6, 7, 9) != 928) bad |= 4;
  if (s4 (1, 2, 3, 4, 5, 0x500000006LL, 9) != 926) bad |= 8;
  if (ub (gb, 100) != 121) bad |= 16;
  if (ub2 (1000, gb, 100) != 1122) bad |= 32;
  put (bad ? "fail\n" : "pass\n");
  return bad;
}
