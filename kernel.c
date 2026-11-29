/*
 * DeppenOS Kernel
 *
 * 32-bit, freestanding (no libc, no GUI):
 *   - VGA text mode console (80x25) with scrolling and hardware cursor
 *   - PS/2 keyboard (scancode set 1, US layout, shift)
 */
#include <stddef.h>
#include <stdint.h>

#define VGA_WIDTH      80
#define VGA_HEIGHT     25
#define VGA_MEMORY     ((volatile uint16_t *)0xB8000)
#define INPUT_SIZE     128

#define COLOR_DEFAULT  0x07    /* light grey on black */
#define COLOR_ACCENT   0x0A    /* light green on black */
#define COLOR_ERROR    0x0C    /* light red on black */

extern uint8_t __bss_start[];
extern uint8_t __bss_end[];

static size_t cursor_row;
static size_t cursor_col;
static uint8_t text_color = COLOR_DEFAULT;   
static int color_text = 9;                   /* user-chosen color of the 'depp>' */

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outw(uint16_t port, uint16_t value)
{
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"(port));
}

static int str_cmp(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

static int str_starts_with(const char *s, const char *prefix)
{
    while (*prefix != '\0') {
        if (*s++ != *prefix++)
            return 0;
    }
    return 1;
}

/* Parses a decimal number. Returns -1 if there is no valid number. */
static int parse_number(const char *s)
{
    int value = 0;

    if (*s < '0' || *s > '9')
        return -1;

    while (*s >= '0' && *s <= '9') {
        value = value * 10 + (*s - '0');
        if (value > 1000)           /* avoid overflow */
            return -1;
        s++;
    }

    if (*s != '\0')
        return -1;

    return value;
}

/* ------------------------------------------------------------ */
/* VGA console                                                  */
/* ------------------------------------------------------------ */

static uint16_t vga_entry(char c, uint8_t color)
{
    return (uint16_t)(unsigned char)c | ((uint16_t)color << 8);
}

static void update_cursor(void)
{
    uint16_t pos = (uint16_t)(cursor_row * VGA_WIDTH + cursor_col);
    outb(0x3D4, 0x0F);
    outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (uint8_t)(pos >> 8));
}

static void set_color(uint8_t color)
{
    text_color = color;
}

/* Sets the color (1..15) of the 'depp>' prompt. */
static void change_color(int tmp)
{
    color_text = tmp;
}

static void clear_screen(void)
{
    for (size_t i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++)
        VGA_MEMORY[i] = vga_entry(' ', COLOR_DEFAULT);

    cursor_row = 0;
    cursor_col = 0;
    update_cursor();
}

static void scroll(void)
{
    for (size_t row = 0; row < VGA_HEIGHT - 1; row++) {
        for (size_t col = 0; col < VGA_WIDTH; col++)
            VGA_MEMORY[row * VGA_WIDTH + col] =
                VGA_MEMORY[(row + 1) * VGA_WIDTH + col];
    }

    for (size_t col = 0; col < VGA_WIDTH; col++)
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + col] =
            vga_entry(' ', COLOR_DEFAULT);

    cursor_row = VGA_HEIGHT - 1;
}

static void put_char(char c)
{
    if (c == '\n') {
        cursor_col = 0;
        cursor_row++;
    } else if (c == '\r') {
        cursor_col = 0;
    } else if (c == '\t') {
        do {
            put_char(' ');
        } while (cursor_col % 4 != 0);
        return;
    } else {
        VGA_MEMORY[cursor_row * VGA_WIDTH + cursor_col] =
            vga_entry(c, text_color);
        cursor_col++;
        if (cursor_col >= VGA_WIDTH) {
            cursor_col = 0;
            cursor_row++;
        }
    }

    while (cursor_row >= VGA_HEIGHT)
        scroll();

    update_cursor();
}

static void print(const char *s)
{
    while (*s != '\0')
        put_char(*s++);
}

static void erase_char(void)
{
    if (cursor_col > 0) {
        cursor_col--;
    } else if (cursor_row > 0) {
        cursor_row--;
        cursor_col = VGA_WIDTH - 1;
    } else {
        return;
    }

    VGA_MEMORY[cursor_row * VGA_WIDTH + cursor_col] =
        vga_entry(' ', COLOR_DEFAULT);
    update_cursor();
}

/* ------------------------------------------------------------ */
/* PS/2 keyboard                                                */
/* ------------------------------------------------------------ */

/*
 * German (QWERTZ) layout, scancode set 1 (index 0..57).
 * The umlauts use their VGA code page 437 byte values.
 */
static const char keymap[58] = {
    0,    0,   '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
    '\xE1', '\xEF', '\b', '\t', 'q', 'w', 'e', 'r', 't', 'z', 'u', 'i',
    'o',  'p', '\x81', '+', '\n', 0,  'a', 's', 'd', 'f', 'g', 'h',
    'j',  'k', 'l',  '\x94', '\x84', '^', 0,  '#', 'y', 'x', 'c', 'v',
    'b',  'n', 'm',  ',', '.', '-', 0,   '*', 0,  ' '
};

static const char keymap_shift[58] = {
    0,    0,   '!', '"', '\x15', '$', '%', '&', '/', '(', ')', '=',
    '?',  '`', '\b', '\t', 'Q', 'W', 'E', 'R', 'T', 'Z', 'U', 'I',
    'O',  'P', '\x9A', '*', '\n', 0,  'A', 'S', 'D', 'F', 'G', 'H',
    'J',  'K', 'L',  '\x99', '\x8E', '\xF8', 0,  '\'', 'Y', 'X', 'C', 'V',
    'B',  'N', 'M',  ';', ':', '_', 0,   '*', 0,  ' '
};

/* AltGr (right Alt) symbols of the German layout. */
static char keymap_altgr(uint8_t scancode)
{
    switch (scancode) {
    case 0x02: return '\xFD';   /* ² */
    case 0x03: return '\xFC';   /* ³ */
    case 0x07: return '{';
    case 0x08: return '[';
    case 0x09: return ']';
    case 0x0A: return '}';
    case 0x0C: return '\\';
    case 0x10: return '@';
    case 0x1B: return '~';
    case 0x32: return '\xE6';   /* µ */
    case 0x56: return '|';
    default:   return 0;
    }
}

static int shift_down;
static int altgr_down;
static int extended_code;

/* Returns 0 when no key is currently available. */
static char read_key(void)
{
    if ((inb(0x64) & 0x01) == 0)
        return 0;

    uint8_t scancode = inb(0x60);

    if (scancode == 0xE0) {         /* prefix for extended keys */
        extended_code = 1;
        return 0;
    }
    if (extended_code) {
        extended_code = 0;
        if (scancode == 0x38)       /* right Alt = AltGr */
            altgr_down = 1;
        else if (scancode == 0xB8)
            altgr_down = 0;
        return 0;
    }

    if (scancode == 0x2A || scancode == 0x36) {
        shift_down = 1;
        return 0;
    }
    if (scancode == 0xAA || scancode == 0xB6) {
        shift_down = 0;
        return 0;
    }
    if (scancode & 0x80)            /* ignore key releases */
        return 0;

    if (altgr_down) {
        char c = keymap_altgr(scancode);
        if (c != 0)
            return c;
    }

    if (scancode == 0x56)           /* ISO key left of Y: < > | */
        return shift_down ? '>' : '<';

    if (scancode < sizeof(keymap))
        return shift_down ? keymap_shift[scancode] : keymap[scancode];

    return 0;
}

static void read_line(char *buffer, size_t size)
{
    size_t len = 0;

    for (;;) {
        char c;

        do {
            c = read_key();
        } while (c == 0);

        if (c == '\n') {
            put_char('\n');
            break;
        }

        if (c == '\b') {
            if (len > 0) {
                len--;
                erase_char();
            }
            continue;
        }

        if (c == '\t')
            continue;

        if ((unsigned char)c >= 32 && (unsigned char)c != 127 &&
            len + 1 < size) {
            buffer[len++] = c;
            put_char(c);
        }
    }

    buffer[len] = '\0';
}

/* ------------------------------------------------------------ */
/* Shell                                                        */
/* ------------------------------------------------------------ */

/*
 * The one intentionally German function: asks the lunch question
 * and answers with a face. 'y' and 'n' work in either case.
 */
static void mittag(void)
{
    print("Habts scho Mittag gessen? [Y/N] ");

    for (;;) {
        char c = read_key();

        if (c == 0)
            continue;

        if (c == 'y' || c == 'Y') {
            put_char('\n');
            set_color(10);
            print(":)\n");
            set_color(COLOR_DEFAULT);
            return;
        }

        if (c == 'n' || c == 'N') {
            put_char('\n');
            set_color(COLOR_ERROR);
            print(":(\n");
            set_color(COLOR_DEFAULT);
            return;
        }

        put_char('\n');
        print("Bitte y oder n eingeben.\n");
        return;
    }
}

static void print_cpu_vendor(void)
{
    uint32_t eax, ebx, ecx, edx;
    char vendor[13];

    __asm__ volatile("cpuid"
                     : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx)
                     : "a"(0));
    (void)eax;

    for (int i = 0; i < 4; i++) {
        vendor[i]     = (char)(ebx >> (i * 8));
        vendor[4 + i] = (char)(edx >> (i * 8));
        vendor[8 + i] = (char)(ecx >> (i * 8));
    }
    vendor[12] = '\0';

    print(vendor);
}

static void print_number(uint32_t value)
{
    char digits[11];
    int i = 0;

    if (value == 0) {
        put_char('0');
        return;
    }

    while (value > 0) {
        digits[i++] = (char)('0' + value % 10);
        value /= 10;
    }

    while (i > 0)
        put_char(digits[--i]);
}

#define CMOS_ADDRESS 0x70
#define CMOS_DATA    0x71

struct date_time {
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
};

static uint8_t cmos_read(uint8_t reg)
{
    outb(CMOS_ADDRESS, reg);
    return inb(CMOS_DATA);
}

static uint8_t bcd_to_bin(uint8_t value)
{
    return (uint8_t)((value & 0x0F) + (value >> 4) * 10);
}

/* Waits until the RTC is not in the middle of an update. */
static void rtc_wait_ready(void)
{
    for (uint32_t i = 0; i < 1000000; i++) {
        if ((cmos_read(0x0A) & 0x80) == 0)      /* UIP bit */
            return;
    }
}

/* Reads the CMOS clock once. The result is UTC (QEMU/sane BIOS default). */
static void rtc_read_once(struct date_time *t)
{
    uint8_t status_b = cmos_read(0x0B);
    int binary = (status_b & 0x04) != 0;
    int hour12 = (status_b & 0x02) != 0;

    uint8_t second   = cmos_read(0x00);
    uint8_t minute   = cmos_read(0x02);
    uint8_t hour_raw = cmos_read(0x04);
    uint8_t day      = cmos_read(0x07);
    uint8_t month    = cmos_read(0x08);
    uint8_t year     = cmos_read(0x09);

    int pm = (hour_raw & 0x80) != 0;    /* PM flag in 12-hour mode */
    uint8_t hour = hour_raw & 0x7F;

    if (!binary) {
        second = bcd_to_bin(second);
        minute = bcd_to_bin(minute);
        hour   = bcd_to_bin(hour);
        day    = bcd_to_bin(day);
        month  = bcd_to_bin(month);
        year   = bcd_to_bin(year);
    }

    if (hour12) {
        if (hour == 12)
            hour = 0;
        if (pm)
            hour += 12;
    }

    t->year   = year + 2000;            /* 21st century */
    t->month  = month;
    t->day    = day;
    t->hour   = hour;
    t->minute = minute;
    t->second = second;
}

static int same_time(const struct date_time *a, const struct date_time *b)
{
    return a->year   == b->year   && a->month  == b->month  &&
           a->day    == b->day    && a->hour   == b->hour   &&
           a->minute == b->minute && a->second == b->second;
}

/* Reads the clock twice and repeats if it changed in between. */
static void rtc_read(struct date_time *t)
{
    struct date_time a, b;

    for (int attempt = 0; attempt < 5; attempt++) {
        rtc_wait_ready();
        rtc_read_once(&a);
        rtc_wait_ready();
        rtc_read_once(&b);
        if (same_time(&a, &b))
            break;
    }

    *t = b;
}

static int is_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

static int days_in_month(int year, int month)
{
    static const int days[12] = { 31, 28, 31, 30, 31, 30,
                                  31, 31, 30, 31, 30, 31 };

    if (month == 2 && is_leap_year(year))
        return 29;
    return days[month - 1];
}

/* Day of week, 0 = Sunday (Sakamoto's algorithm). */
static int weekday(int year, int month, int day)
{
    static const int offsets[12] = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 };

    if (month < 3)
        year -= 1;

    return (year + year / 4 - year / 100 + year / 400 +
            offsets[month - 1] + day) % 7;
}

/* Date of the last Sunday in the given month. */
static int last_sunday(int year, int month)
{
    int last = days_in_month(year, month);
    return last - weekday(year, month, last);
}

/*
 * EU summer time: from the last Sunday in March to the last Sunday in
 * October (both at 01:00 UTC). Austria is CET (UTC+1) or CEST (UTC+2).
 */
static int austria_offset(const struct date_time *utc)
{
    int start, end, dst = 0;

    start = last_sunday(utc->year, 3);
    end   = last_sunday(utc->year, 10);

    if (utc->month > 3 && utc->month < 10) {
        dst = 1;
    } else if (utc->month == 3) {
        dst = utc->day > start ||
              (utc->day == start && utc->hour >= 1);
    } else if (utc->month == 10) {
        dst = utc->day < end ||
              (utc->day == end && utc->hour < 1);
    }

    return dst ? 2 : 1;
}

static void add_hours(struct date_time *t, int hours)
{
    t->hour += hours;

    while (t->hour >= 24) {
        t->hour -= 24;
        t->day++;

        if (t->day > days_in_month(t->year, t->month)) {
            t->day = 1;
            t->month++;
            if (t->month > 12) {
                t->month = 1;
                t->year++;
            }
        }
    }
}

static void print_two_digits(int value)
{
    put_char((char)('0' + (value / 10) % 10));
    put_char((char)('0' + value % 10));
}

static const char *weekday_name(int year, int month, int day)
{
    static const char *names[7] = {
        "Sunday", "Monday", "Tuesday", "Wednesday",
        "Thursday", "Friday", "Saturday"
    };

    return names[weekday(year, month, day)];
}

/* Prints today's date and the current time in Austria. */
static void check_date(void)
{
    struct date_time utc;
    struct date_time local;
    int offset;

    rtc_read(&utc);
    offset = austria_offset(&utc);
    local = utc;
    add_hours(&local, offset);

    print("Date: ");
    print_two_digits(local.day);
    put_char('.');
    print_two_digits(local.month);
    put_char('.');
    print_number((uint32_t)local.year);
    print(" (");
    print(weekday_name(local.year, local.month, local.day));
    print("),\nTime:  ");
    print_two_digits(local.hour);
    put_char(':');
    print_two_digits(local.minute);
    put_char(':');
    print_two_digits(local.second);
    print(" (");
    print(offset == 2 ? "CEST, UTC+2" : "CET, UTC+1");
    print(")\n");
}

static void cmd_info(void)
{
    print("DeppenOS 0.1\n");
    print("  Kernel:   32-bit protected mode, freestanding C\n");
    print("  CPU:      ");
    print_cpu_vendor();
    put_char('\n');
    print("  Video:    VGA text mode, 80x25 characters\n");
    print("  Keyboard: PS/2, scancode set 1 (German QWERTZ layout)\n");
    print("  Memory:   ");
    print_number((uint32_t)(__bss_end - __bss_start));
    print(" bytes BSS, total 33280 bytes\n");
}

static void cmd_help(void)
{
    set_color(9);
    print("Commands:\n");
    set_color(COLOR_DEFAULT);
    print("  help          Show this help\n");
    print("  clear         Clear the screen\n");
    print("  echo <text>   Print text\n");
    print("  info          Show system information\n");
    print("  date          Show today's date and time\n");
    print("  color <1-15>  Change the prompt color\n");
    print("  reboot        Reboot the machine\n");
    print("  shutdown      Power off the machine (ACPI)\n");
    print("  halt          Halt the CPU\n");
}

static void cmd_color(const char *arg)
{
    int value = parse_number(arg);

    if (value < 1 || value > 15) {
        set_color(COLOR_ERROR);
        print("Usage: color <1-15>\n");
        set_color(COLOR_DEFAULT);
        return;
    }

    change_color(value);
    print("Color changed.\n");
}

/*
 * Power off via ACPI. The PM1a control register is at 0x604 on QEMU's
 * i440fx, 0x4004 on VirtualBox and 0xB004 on Bochs. Writing SLP_EN
 * requests a soft off; QEMU/Bochs use SLP_TYP 0 while VirtualBox uses
 * the S5 type (5 << 10). If the machine does not support it, the CPU
 * is halted as a fallback.
 */
static void shutdown(void)
{
    print("Shutting down...\n");

    outw(0x604, 0x2000);
    outw(0x4004, 0x3400);
    outw(0xB004, 0x2000);

    for (;;)
        __asm__ volatile("cli; hlt");
}

static void execute(const char *line)
{
    if (line[0] == '\0')
        return;

    if (str_cmp(line, "help") == 0) {
        cmd_help();
    } else if (str_cmp(line, "clear") == 0) {
        clear_screen();
    } else if (str_cmp(line, "info") == 0) {
        cmd_info();
    } else if (str_cmp(line, "date") == 0) {
        check_date();
    } else if (str_starts_with(line, "echo ")) {
        print(line + 5);
        put_char('\n');
    } else if (str_cmp(line, "mittag") == 0 ||
               str_cmp(line, "Mittag") == 0) {
        mittag();
    } else if (str_cmp(line, "color") == 0) {
        cmd_color("");
    } else if (str_starts_with(line, "color ")) {
        cmd_color(line + 6);
    } else if (str_cmp(line, "reboot") == 0) {
        print("Rebooting...\n");
        outb(0x64, 0xFE);           /* keyboard controller: reset */
        for (;;)
            __asm__ volatile("cli; hlt");
    } else if (str_cmp(line, "shutdown") == 0) {
        shutdown();
    } else if (str_cmp(line, "halt") == 0) {
        print("CPU halted.\n");
        for (;;)
            __asm__ volatile("cli; hlt");
    } else {
        set_color(COLOR_ERROR);
        print("Error.\n");
        set_color(COLOR_DEFAULT);
        print("type 'help' for a list of commands.\n");
    }
}

static void print_banner(void)
{
    set_color(9);
    print("DeppenOS 0.1\n");
    set_color(COLOR_DEFAULT);
    print("32-bit protected mode | VGA text mode | PS/2 keyboard\n");
    print("Type 'help' for a list of commands.\n\n");
}

void kernel_main(void)
{
    clear_screen();
    print_banner();

    char line[INPUT_SIZE];

    for (;;) {
        set_color((uint8_t)color_text);
        print("depp> ");
        set_color(COLOR_DEFAULT);

        read_line(line, sizeof(line));
        execute(line);
    }
}

__attribute__((section(".text.entry"), noreturn))
void _start(void)
{
    for (uint8_t *p = __bss_start; p < __bss_end; p++)
        *p = 0;

    kernel_main();

    for (;;)
        __asm__ volatile("cli; hlt");
}