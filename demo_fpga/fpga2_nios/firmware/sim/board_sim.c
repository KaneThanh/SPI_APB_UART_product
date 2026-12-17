/* board_sim.exe: giả lập 2 board cho app PC (UartDemo.exe), chạy theo thời gian thật.
 *   JTAG: app chạy file này thay cho juart-terminal -> stdin = lệnh (CFG, BAUD, DUMP...), stdout = dòng ST/EV.
 *   UART: app nối TCP 127.0.0.1:<port> (mặc định 5000) thay cho COM; gói xem sim/TESTPLAN.md.
 * Tuỳ chọn trong board_sim.ini cùng thư mục: port=5000, cpu_us=5, stuck=0 (mặt nạ dây kẹt 0: 1 tx_done, 2 rx_done, 4 parity_err, 8 irq).
 * Đọc theo thứ tự: main -> loop -> pump_tcp / pump_stdout; stdin đọc ở luồng riêng vì Windows không select() được pipe. */
#include "sim_core.h"
#include "../test/mock_hw.h"
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static CRITICAL_SECTION cs;
static char in_lines[8192]; static int in_n;          /* dòng stdin chờ chuyển vào sim (giữa 2 luồng) */
static volatile int in_eof;

/* Luồng đọc stdin: app đóng pipe (bấm Ngắt Nios) thì thoát chương trình. */
static DWORD WINAPI stdin_thread(LPVOID arg)
{
    (void)arg;
    char line[256];
    while (fgets(line, sizeof line, stdin)) {
        EnterCriticalSection(&cs);
        int len = (int)strlen(line);
        if (in_n + len < (int)sizeof in_lines) { memcpy(in_lines + in_n, line, len); in_n += len; }
        LeaveCriticalSection(&cs);
    }
    in_eof = 1;
    return 0;
}

/* Chuyển các dòng đã đọc vào sim (bỏ \r\n). */
static void pump_stdin(void)
{
    EnterCriticalSection(&cs);
    char *p = in_lines, *nl;
    while ((nl = memchr(p, '\n', in_n - (int)(p - in_lines)))) {
        *nl = 0;
        if (nl > p && nl[-1] == '\r') nl[-1] = 0;
        if ((uint8_t)p[0] == 0xEF && (uint8_t)p[1] == 0xBB && (uint8_t)p[2] == 0xBF) p += 3;   /* BOM UTF-8 (một số chương trình gửi kèm) */
        if (*p) sim_jtag_line(p);
        p = nl + 1;
    }
    int rest = in_n - (int)(p - in_lines);
    memmove(in_lines, p, rest); in_n = rest;
    LeaveCriticalSection(&cs);
}

static void pump_stdout(void)
{
    char buf[1024]; int n;
    while ((n = sim_take_jtag(buf, sizeof buf)) > 0) fwrite(buf, 1, n, stdout);
    fflush(stdout);
}

/* 1 app TCP tại một lúc; socket không chặn để vòng chính không bao giờ đứng. */
static SOCKET lis = INVALID_SOCKET, cli = INVALID_SOCKET;
static void pump_tcp(void)
{
    if (cli == INVALID_SOCKET) {
        cli = accept(lis, NULL, NULL);
        if (cli == INVALID_SOCKET) return;
        u_long nb = 1; ioctlsocket(cli, FIONBIO, &nb);
        int one = 1; setsockopt(cli, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
        fprintf(stderr, "board_sim: app noi UART (TCP)\n");
    }
    uint8_t buf[512]; int n;
    while ((n = recv(cli, (char *)buf, sizeof buf, 0)) > 0) sim_from_app(buf, n);
    if (n == 0 || (n < 0 && WSAGetLastError() != WSAEWOULDBLOCK)) {
        closesocket(cli); cli = INVALID_SOCKET; fprintf(stderr, "board_sim: app ngat UART\n"); return;
    }
    while ((n = sim_take_to_app(buf, sizeof buf)) > 0) send(cli, (const char *)buf, n, 0);
}

static void read_ini(const char *exe, int *port)
{
    char path[MAX_PATH]; strncpy(path, exe, sizeof path - 20); path[sizeof path - 20] = 0;
    char *slash = strrchr(path, '\\'); strcpy(slash ? slash + 1 : path, "board_sim.ini");
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128]; unsigned v;
    while (fgets(line, sizeof line, f)) {
        if (sscanf(line, "port=%u", &v) == 1) *port = (int)v;
        if (sscanf(line, "cpu_us=%u", &v) == 1) sim_cpu_t = v * 10;
        if (sscanf(line, "stuck=%u", &v) == 1) mock_pin_stuck0 = v;
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    (void)argc;
    int port = 5000;
    InitializeCriticalSection(&cs);
    WSADATA w; WSAStartup(MAKEWORD(2, 2), &w);
    sim_init();
    read_ini(argv[0], &port);                      /* sau sim_init: mock_reset xoá mock_pin_stuck0 */

    lis = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = {0}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   /* chỉ máy này, không mở cổng ra mạng */
    if (bind(lis, (struct sockaddr *)&a, sizeof a) || listen(lis, 1)) {
        fprintf(stderr, "board_sim: khong mo duoc TCP %d (dang co board_sim khac?)\n", port); return 1;
    }
    u_long nb = 1; ioctlsocket(lis, FIONBIO, &nb);
    fprintf(stderr, "board_sim: UART tai 127.0.0.1:%d, cpu %u us/vong, stuck=%lu\n", port, sim_cpu_t / 10, (unsigned long)mock_pin_stuck0);
    CreateThread(NULL, 0, stdin_thread, NULL, 0, NULL);

    /* Đồng hồ ảo bám đồng hồ thật: chạy trước thì ngủ 1 ms; chậm hơn (PC bận) thì chạy bù, không nhảy cóc,
     * để không sinh overrun giả do PC chứ không do firmware. */
    LARGE_INTEGER f, t0, t; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    timeBeginPeriod(1);
    while (!in_eof) {
        QueryPerformanceCounter(&t);
        uint64_t wall = (uint64_t)((t.QuadPart - t0.QuadPart) * 10000000.0 / f.QuadPart);
        pump_stdin();
        pump_tcp();
        if (mock_t < wall) sim_run_until(mock_t + 5000 < wall ? mock_t + 5000 : wall);   /* tối đa 0,5 ms mỗi lượt */
        else Sleep(1);
        pump_tcp();
        pump_stdout();
    }
    timeEndPeriod(1);
    return 0;
}
