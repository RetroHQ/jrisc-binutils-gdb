/* Byte and halfword stores through pointers into the stack.
   The code is linked into DRAM, as it is too big for local RAM without
   overlays.
# mach: gpu dsp
# cc(gpu): -O2 -Wl,-Ttext=0x4000
# cc(dsp): -O2 -mdsp -Wl,-Ttext=0x4000
# sim: --allow-dram-execution
*/
#define CONSOLE (*(volatile unsigned int *) 0xf0fff0)
#define NI __attribute__ ((noinline))
static void put (const char *s) { while (*s) CONSOLE = *s++; }
NI void set_char (char *p, int v) { *p = v; }
NI void set_short (short *p, int v) { *p = v; }
NI int fill (char *p, int n) { for (int i = 0; i < n; i++) p[i] = i + 1; return 0; }
int main (void)
{
  int bad = 0;
  char c = 1; short s = 2;
  set_char (&c, 5); set_short (&s, -3);
  if (c != 5) bad |= 1;
  if (s != -3) bad |= 2;
  char buf[8];
  fill (buf, 8);
  for (int i = 0; i < 8; i++)
    if (buf[i] != i + 1) bad |= 4;
  put (bad ? "fail\n" : "pass\n");
  return bad;
}
