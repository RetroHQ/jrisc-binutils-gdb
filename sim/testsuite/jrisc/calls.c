/* Calls, frames, stack arguments, varargs, structs, switch tables,
   function pointers, recursion and narrow stack variables.
   The code is linked into DRAM, as it is too big for local RAM without
   overlays.
# mach: gpu dsp
# cc(gpu): -O2 -Wl,-Ttext=0x4000
# cc(dsp): -O2 -mdsp -Wl,-Ttext=0x4000
# sim: --allow-dram-execution
*/

#include <stdarg.h>

#define CONSOLE (*(volatile unsigned int *) 0xf0fff0)
static int failures;
static void put (const char *s) { while (*s) CONSOLE = *s++; }
static void putnum (unsigned v)
{
  unsigned buf[12]; int i = 0;
  do buf[i++] = '0' + v % 10; while ((v /= 10) != 0);
  while (i) CONSOLE = buf[--i];
}
static void __attribute__ ((noinline)) fail (int line)
{
  failures++;
  put ("FAIL line "); putnum (line); put ("\n");
}
#define CHECK(c) do { if (!(c)) fail (__LINE__); } while (0)
#define NI __attribute__ ((noinline))

/* There is no C library yet; GCC may call these for block moves.  */
void *memcpy (void *d, const void *s, unsigned long n)
{
  char *dp = d; const char *sp = s;
  while (n--) *dp++ = *sp++;
  return d;
}
void *memset (void *d, int c, unsigned long n)
{
  char *dp = d;
  while (n--) *dp++ = c;
  return d;
}

volatile int zero = 0;

NI int many (int a, int b, int c, int d, int e, int f, int g, int h, int i)
{
  return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h + 9 * i;
}

NI long long many64 (int a, long long b, int c, long long d, long long e)
{
  return a + b * 3 + c - d + (e >> 1);
}

NI int sum (int n, ...)
{
  va_list ap;
  int s = 0;
  va_start (ap, n);
  while (n--)
    s += va_arg (ap, int);
  va_end (ap);
  return s;
}

NI long long sumll (int n, ...)
{
  va_list ap;
  long long s = 0;
  va_start (ap, n);
  while (n--)
    s += va_arg (ap, long long);
  va_end (ap);
  return s;
}

NI double sumd (int n, ...)
{
  va_list ap;
  double s = 0;
  va_start (ap, n);
  while (n--)
    s += va_arg (ap, double);
  va_end (ap);
  return s;
}

struct small { short a; char b; };
struct pair { int x, y; };
struct big { int v[7]; char c; };

NI struct small mk_small (int a, int b) { struct small s = { a, b }; return s; }
NI struct pair mk_pair (int x, int y) { struct pair p = { x, y }; return p; }
NI struct big mk_big (int k)
{
  struct big b;
  for (int i = 0; i < 7; i++)
    b.v[i] = k * i;
  b.c = k;
  return b;
}
NI int use_big (struct big b, int k) { return b.v[6] + b.c + k; }
NI int use_pair (struct pair p) { return p.x * 100 + p.y; }

NI int fib (int n) { return n < 2 ? n : fib (n - 1) + fib (n - 2); }
NI unsigned ack (unsigned m, unsigned n)
{
  if (m == 0) return n + 1;
  if (n == 0) return ack (m - 1, 1);
  return ack (m - 1, ack (m, n - 1));
}

NI int sw (int x)
{
  switch (x)
    {
    case 0: return 11;
    case 1: return 22;
    case 2: return 33;
    case 3: return 44;
    case 4: return 55;
    case 5: return 66;
    case 6: return 77;
    case 7: return 88;
    case 9: return 99;
    case 12: return 1212;
    default: return -1;
    }
}

NI int sw_sparse (unsigned x)
{
  switch (x)
    {
    case 1: return 1;
    case 100: return 2;
    case 1000: return 3;
    case 100000: return 4;
    case 0x80000000: return 5;
    default: return 0;
    }
}

static int add1 (int x) { return x + 1; }
static int dbl (int x) { return x * 2; }
static int (*const fns[]) (int) = { add1, dbl };
NI int apply (int (*f) (int), int x) { return f (x); }

/* Narrow variables that live on the stack (address taken).  */
NI void set_char (char *p, int v) { *p = v; }
NI void set_short (short *p, int v) { *p = v; }
NI int narrow_locals (int k)
{
  char c1 = 1, c2 = 2, c3 = 3, c4 = 4;
  short s1 = 0x1111, s2 = 0x2222;
  unsigned char uc = 200;
  c2 = k + zero;
  s1 = -k + zero;
  int r = c1 + c2 * 10 + c3 * 100 + c4 * 1000 + s1 + s2 + uc;
  return r;
}

NI int char_array (int n)
{
  char buf[13];
  unsigned short h[5];
  for (int i = 0; i < 13; i++)
    buf[i] = i * n;
  for (int i = 0; i < 5; i++)
    h[i] = 1000 * i + n;
  int s = 0;
  for (int i = 0; i < 13; i++)
    s += buf[i];
  for (int i = 0; i < 5; i++)
    s += h[i];
  return s;
}

/* Lots of live values: forces callee-saved registers and spills.  */
NI int pressure (int a, int b)
{
  int v[24];
  for (int i = 0; i < 24; i++)
    v[i] = a * i + b;
  int x0 = v[0], x1 = v[1], x2 = v[2], x3 = v[3], x4 = v[4], x5 = v[5];
  int x6 = v[6], x7 = v[7], x8 = v[8], x9 = v[9], x10 = v[10], x11 = v[11];
  int x12 = v[12], x13 = v[13], x14 = v[14], x15 = v[15], x16 = v[16];
  int x17 = v[17], x18 = v[18], x19 = v[19], x20 = v[20], x21 = v[21];
  int r = fib (zero + 5);
  return r + x0 + x1 * 2 + x2 * 3 + x3 + x4 + x5 + x6 * x7 + x8 + x9 - x10
	 + x11 + x12 + x13 + x14 + x15 + x16 + x17 + x18 * x19 + x20 + x21;
}

NI int pressure_ref (int a, int b)
{
  int v[24];
  for (int i = 0; i < 24; i++)
    v[i] = a * i + b;
  return 5 + v[0] + v[1] * 2 + v[2] * 3 + v[3] + v[4] + v[5] + v[6] * v[7]
	 + v[8] + v[9] - v[10] + v[11] + v[12] + v[13] + v[14] + v[15]
	 + v[16] + v[17] + v[18] * v[19] + v[20] + v[21];
}

/* A big frame: offsets beyond the (r15+n) range.  */
NI int big_frame (int k)
{
  volatile int a[100];
  for (int i = 0; i < 100; i++)
    a[i] = i * k;
  return a[0] + a[33] + a[99];
}

NI int alloca_test (int n)
{
  int *p = __builtin_alloca (n * sizeof (int));
  for (int i = 0; i < n; i++)
    p[i] = i;
  int s = 0;
  for (int i = 0; i < n; i++)
    s += p[i];
  return s;
}

/* A long loop body: the backward branch needs the long form.  */
NI unsigned long_loop (unsigned n)
{
  unsigned a = 1, b = 2, c = 3;
  for (unsigned i = 0; i < n; i++)
    {
      a = a * 3 + b; b ^= a >> 3; c += a ^ b;
      a = a * 5 + c; b ^= c << 2; c += a - b;
      a = a * 7 + b; b ^= a >> 5; c += a | b;
      a = a * 9 + c; b ^= c << 1; c += a & b;
    }
  return a + b + c;
}

static unsigned long_loop_ref (unsigned n)
{
  volatile unsigned a = 1, b = 2, c = 3;
  for (unsigned i = 0; i < n; i++)
    {
      a = a * 3 + b; b ^= a >> 3; c += a ^ b;
      a = a * 5 + c; b ^= c << 2; c += a - b;
      a = a * 7 + b; b ^= a >> 5; c += a | b;
      a = a * 9 + c; b ^= c << 1; c += a & b;
    }
  return a + b + c;
}

/* Global narrow data (main RAM when linked there).  */
char gchars[10] = "abcdefghi";
short gshorts[4] = { 1, -2, 3, -4 };
struct { char a; short b; char c; int d; } gpacked = { 1, 2, 3, 4 };

int main (void)
{
  CHECK (many (1, 2, 3, 4, 5, 6, 7, 8, 9) == 285);
  CHECK (many64 (1, 0x100000000LL, 2, 5, 0x200000000LL) == 0x400000000LL - 2);
  CHECK (sum (0) == 0);
  CHECK (sum (3, 1, 2, 3) == 6);
  CHECK (sum (8, 1, 2, 3, 4, 5, 6, 7, 8) == 36);
  CHECK (sumll (3, 1LL, 0x100000000LL, -2LL) == 0xffffffffLL);
  CHECK (sumd (3, 0.5, 0.25, 1.0) == 1.75);

  struct small s = mk_small (-3, 7);
  CHECK (s.a == -3 && s.b == 7);
  struct pair p = mk_pair (12, 34);
  CHECK (p.x == 12 && p.y == 34);
  CHECK (use_pair (p) == 1234);
  struct big b = mk_big (3);
  CHECK (b.v[0] == 0 && b.v[6] == 18 && b.c == 3);
  CHECK (use_big (b, 100) == 121);

  CHECK (fib (15) == 610);
  CHECK (ack (2, 3) == 9);

  static const int sw_expect[] = { 11, 22, 33, 44, 55, 66, 77, 88, -1, 99,
				   -1, -1, 1212, -1 };
  for (int i = 0; i < 14; i++)
    CHECK (sw (i) == sw_expect[i]);
  CHECK (sw (-1) == -1);
  CHECK (sw_sparse (100) == 2 && sw_sparse (100000) == 4
	 && sw_sparse (0x80000000) == 5 && sw_sparse (7) == 0);

  CHECK (apply (fns[0], 41) == 42);
  CHECK (apply (fns[1], 21) == 42);
  CHECK (fns[zero] (1) == 2);

  CHECK (narrow_locals (5) == 1 + 50 + 300 + 4000 - 5 + 0x2222 + 200);
  CHECK (narrow_locals (-7) == 1 - 70 + 300 + 4000 + 7 + 0x2222 + 200);
  CHECK (char_array (3) == (0 + 3 + 6 + 9 + 12 + 15 + 18 + 21 + 24 + 27 + 30
			    + 33 + 36) + 10000 + 15);
  CHECK (char_array (20) == ((0 + 20 + 40 + 60 + 80 + 100 + 120 + (signed char) 140
			      + (signed char) 160 + (signed char) 180
			      + (signed char) 200 + (signed char) 220
			      + (signed char) 240) + 10000 + 100));
  CHECK (pressure (3, 7) == pressure_ref (3, 7));
  CHECK (big_frame (2) == 0 + 66 + 198);
  CHECK (alloca_test (10) == 45);
  CHECK (long_loop (100) == long_loop_ref (100));

  CHECK (gchars[0] == 'a' && gchars[8] == 'i');
  gchars[3] = 'X';
  CHECK (gchars[2] == 'c' && gchars[3] == 'X' && gchars[4] == 'e');
  CHECK (gshorts[1] == -2 && gshorts[3] == -4);
  gshorts[2] = 0x7fff;
  CHECK (gshorts[1] == -2 && gshorts[2] == 0x7fff && gshorts[3] == -4);
  CHECK (gpacked.a == 1 && gpacked.b == 2 && gpacked.c == 3 && gpacked.d == 4);

  put (failures ? "fail\n" : "pass\n");
  return failures;
}
