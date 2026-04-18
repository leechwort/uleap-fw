/* Semihosting _write implementation.
 *
 * When USE_SEMIHOSTING is defined, this overrides the weak _write in
 * syscalls.c and redirects stdout to the debug probe via the ARM
 * semihosting BKPT 0xAB ABI. OpenOCD (run with `arm semihosting enable`)
 * intercepts the halt, reads the buffer from target RAM, and writes it to
 * its own stdout — giving you printf() in the host terminal.
 *
 * The DHCSR.C_DEBUGEN check makes _write a silent no-op when no debugger
 * is attached. Without it, BKPT 0xAB would escalate to a HardFault on a
 * standalone boot.
 */

#ifdef USE_SEMIHOSTING

#include <unistd.h>
#include <stdint.h>

#define SEMIHOST_SYS_WRITE 0x05

#define DHCSR_ADDR 0xE000EDF0UL
#define DHCSR_C_DEBUGEN (1UL << 0)

static inline int semihost_call(int op, const void *arg)
{
  register int r0 __asm("r0") = op;
  register const void *r1 __asm("r1") = arg;
  __asm volatile("bkpt 0xAB" : "+r"(r0) : "r"(r1) : "memory");
  return r0;
}

int _write(int file, char *ptr, int len)
{
  (void)file;

  if ((*(volatile uint32_t *)DHCSR_ADDR & DHCSR_C_DEBUGEN) == 0) {
    return len;
  }

  struct {
    int32_t fd;
    const char *buf;
    int32_t len;
  } args = { 1, ptr, len };

  int not_written = semihost_call(SEMIHOST_SYS_WRITE, &args);
  return len - not_written;
}

#endif /* USE_SEMIHOSTING */
