// Giải mã thanh ghi của IP apb_uart và giao thức dòng chữ Nios <-> PC.
// Không phụ thuộc giao diện, để self-test kiểm được mà không cần board.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;

// Một dòng "ST ..." Nios gửi lên, đã tách thành từng trường.
sealed class StatusLine
{
    public int Stat, Rx, Cfg, Baud, Ier, B6;
    public string Pins;          // 4 ký tự: tx_done, rx_done, parity_err, irq
    public int[] Counters;       // nhận / echo / parity_err / frame_err / overrun / pslverr
    public bool Hold;            // Nios đang tạm dừng đọc RXDATA (lệnh HOLD hoặc SW2); firmware cũ không gửi -> false
    // Chẩn đoán (firmware điều khiển theo dây; bản cũ không gửi -> null):
    public int? Mis;             // số lần dây rx_done/tx_done lệch STAT (lưới 50 ms) -> > 0 là dây chập chờn
    public int? Tmax;            // vòng lặp firmware lâu nhất (µs) -> vượt 1 ký tự là CPU không kịp
    public int? Drop;            // byte echo bỏ vì hàng đợi đầy -> chuỗi quá dài, không phải lỗi IP
    public int? Tslow;           // vòng có lệnh PC hoặc việc chậm lâu nhất (µs): chỉ chạy khi RX yên, chỉ để tham khảo
    public bool Pslverr { get { return (B6 & 1) != 0; } }   // B6 bit 0
    public bool CmdErr  { get { return (B6 & 2) != 0; } }   // B6 bit 1
}

static class IpStatus
{
    // Tên bit theo spec: STAT[0..7]. Dùng chung cho giải mã chữ và cho 8 đèn trên app.
    public static readonly string[] StatBits =
        { "tx_done", "rx_done", "parity_err", "rx_busy", "tx_dis", "rx_dis", "frame_err", "overrun" };
    public static readonly string[] IerBits = { "tx_done_ie", "rx_done_ie", "err_ie" };
    public const double Pclk = 25e6;   // FPGA1 chạy 25 MHz (PLL), giống spec

    static string Names(int value, string[] names)
    {
        return string.Join(", ", names.Where((n, i) => (value >> i & 1) != 0));
    }

    public static string DecodeStat(int stat) { return Names(stat, StatBits); }

    // Cờ lỗi STAT: [2] parity_err, [6] frame_err, [7] overrun. OR dồn để đèn lỗi giữ đến khi người dùng xoá.
    public const int ErrorBits = 0xC4;
    public static int LatchErrors(int latched, int stat) { return latched | (stat & ErrorBits); }

    // Bộ đếm n= tăng (thứ tự nhận/echo/parity/frame/overrun/pslverr) cũng nghĩa là cờ lỗi đã xảy ra.
    public static int LatchCounters(int latched, int[] before, int[] now)
    {
        if (before == null || now == null || before.Length < 5 || now.Length < 5) return latched;
        if (now[2] > before[2]) latched |= 0x04;
        if (now[3] > before[3]) latched |= 0x40;
        if (now[4] > before[4]) latched |= 0x80;
        return latched;
    }
    public static string DecodeIer(int ier)   { return Names(ier, IerBits); }

    // CFG: [1:0] = số bit - 5, [2] = 2 stop, [3] = bật parity, [4] = chẵn (1) / lẻ (0), [5] tx_dis, [6] rx_dis.
    public static string DecodeCfg(int cfg)
    {
        int bits = 5 + (cfg & 3);
        char parity = (cfg & 8) == 0 ? 'N' : (cfg & 16) != 0 ? 'E' : 'O';
        int stop = (cfg & 4) != 0 ? 2 : 1;
        string text = "" + bits + parity + stop;
        if ((cfg & 32) != 0) text += " tx_dis";
        if ((cfg & 64) != 0) text += " rx_dis";
        return text;
    }

    // BAUD: [11:0] div_int, [15:12] div_frac; một bit dài 16*div_int + div_frac chu kỳ pclk.
    // div_int = 0 là giá trị IP từ chối (lỗi E5), nên trả null thay vì chia cho số nhỏ ra kết quả vô nghĩa.
    public static int? BaudRate(int baud)
    {
        int divInt = baud & 0xFFF, divFrac = baud >> 12 & 0xF;
        if (divInt == 0) return null;
        return (int)Math.Round(Pclk / (16 * divInt + divFrac));
    }

    // Ngược của DecodeCfg: từ 3 ô chọn trên app ra giá trị CFG. parity: 'N', 'O', 'E'.
    public static int BuildCfg(int dataBits, char parity, int stopBits)
    {
        int cfg = dataBits - 5;                 // [1:0]
        if (stopBits == 2) cfg |= 4;            // [2]
        if (parity != 'N') cfg |= 8;            // [3] bật parity
        if (parity == 'E') cfg |= 16;           // [4] chẵn; lẻ giữ 0
        return cfg;
    }

    // Ngược của BaudRate: chu kỳ/bit = round(pclk / baud) = 16*div_int + div_frac.
    public static int BaudValue(int baudRate)
    {
        int cycles = (int)Math.Round(Pclk / baudRate);
        return (cycles % 16) << 12 | (cycles / 16);   // [15:12] div_frac, [11:0] div_int
    }

    // Windows SerialPort: 5 data bit chỉ đi với 1 hoặc 1,5 stop. IP thì hỗ trợ 5 bit + 2 stop,
    // nên đây là giới hạn phía PC. Trả câu báo lỗi, hoặc null nếu mở được.
    public static string PcFrameError(int dataBits, int stopBits)
    {
        return dataBits == 5 && stopBits == 2 ? "Windows không mở được COM với 5 data bit + 2 stop (giới hạn PC, không phải IP)" : null;
    }

    public static string CfgCommand(int cfg)   { return "CFG " + cfg.ToString("X2"); }
    public static string BaudCommand(int baud) { return "BAUD " + baud.ToString("X4"); }
    public static string IerCommand(int ier)   { return "IER " + ier.ToString("X"); }
    public static string EchoCommand(bool on)  { return "ECHO " + (on ? "1" : "0"); }
    public static string HoldCommand(bool on)  { return "HOLD " + (on ? "1" : "0"); }
    public const string DumpCommand = "DUMP";

    // Tách dòng "ST k=v k=v ...". Trả null kèm error khi dòng ST hỏng;
    // trả null với error = null khi dòng không phải ST (EV, chữ khác) để app chỉ ghi log.
    public static StatusLine ParseStatus(string line, out string error)
    {
        error = null;
        var parts = (line ?? "").Trim().Split(new[] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
        if (parts.Length == 0 || parts[0] != "ST") return null;

        var map = new Dictionary<string, string>();
        foreach (var p in parts.Skip(1))
        {
            int eq = p.IndexOf('=');
            if (eq > 0) map[p.Substring(0, eq)] = p.Substring(eq + 1);   // khóa lạ vẫn giữ, chỉ không dùng
        }
        try
        {
            var s = new StatusLine
            {
                Stat = Hex(map, "stat"), Rx = Hex(map, "rx"), Cfg = Hex(map, "cfg"),
                Baud = Hex(map, "baud"), Ier = Hex(map, "ier"), B6 = Hex(map, "b6"),
                Pins = Need(map, "pin"),
                Counters = Need(map, "n").Split('/').Select(x => int.Parse(x, NumberStyles.HexNumber, CultureInfo.InvariantCulture)).ToArray(),   // hex: firmware không chia 10
                Hold = map.ContainsKey("hold") && map["hold"] == "1",  // tuỳ chọn: firmware cũ không có
                Mis = Opt(map, "mis"), Tmax = Opt(map, "tmax"), Drop = Opt(map, "drop"), Tslow = Opt(map, "tslow")
            };
            if (s.Pins.Length != 4 || s.Pins.Any(c => c != '0' && c != '1'))
                throw new FormatException("pin phải là 4 ký tự 0/1");
            return s;
        }
        catch (Exception e) { error = e.Message; return null; }   // không trả kết quả nửa vời
    }

    static string Need(Dictionary<string, string> map, string key)
    {
        string v;
        if (!map.TryGetValue(key, out v)) throw new FormatException("thiếu " + key + "=");
        return v;
    }

    // Trường hex tuỳ chọn (firmware in hex để khỏi phép chia): thiếu -> null (firmware cũ); có mà không phải số -> lỗi cả dòng.
    static int? Opt(Dictionary<string, string> map, string key)
    {
        string t; int v;
        if (!map.TryGetValue(key, out t)) return null;
        if (!int.TryParse(t, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out v)) throw new FormatException(key + " không phải số");
        return v;
    }

    // Thời gian 1 ký tự (µs) theo CFG và BAUD của IP: ngân sách để so với tmax. null khi BAUD không hợp lệ.
    public static double? CharTimeUs(int cfg, int baud)
    {
        int divInt = baud & 0xFFF, divFrac = baud >> 12 & 0xF;
        if (divInt == 0) return null;
        int bits = 1 + (5 + (cfg & 3)) + ((cfg & 8) != 0 ? 1 : 0) + ((cfg & 4) != 0 ? 2 : 1);   // start + data + parity + stop
        return bits * (16.0 * divInt + divFrac) / Pclk * 1e6;
    }

    static int Hex(Dictionary<string, string> map, string key)
    {
        int v;
        if (!int.TryParse(Need(map, key), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out v))
            throw new FormatException(key + " không phải số hex");
        return v;
    }
}

// So byte PC gửi đi với byte FPGA echo về, theo đúng thứ tự.
sealed class EchoChecker
{
    readonly Queue<byte> waiting = new Queue<byte>();
    public int Match, Mismatch, Extra;
    public int Pending { get { return waiting.Count; } }

    public void Sent(byte[] data) { foreach (var b in data) waiting.Enqueue(b); }

    public void Received(byte[] data)
    {
        foreach (var b in data)
        {
            if (waiting.Count == 0) { Extra++; continue; }   // không có byte nào đang chờ: byte lạ
            if (waiting.Dequeue() == b) Match++; else Mismatch++;
        }
    }

    public void Reset() { waiting.Clear(); Match = Mismatch = Extra = 0; }

    public string Summary()
    {
        return "khớp " + Match + " | sai " + Mismatch + " | đang chờ " + Pending + " | dư " + Extra;
    }
}
