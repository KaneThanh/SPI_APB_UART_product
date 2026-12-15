// Self-test theo TESTPLAN.md. Viết trước IpStatus.cs, từ spec, để test không "khớp theo code".
// Chạy: UartDemo.exe --self-test  →  self-test.txt
using System;
using System.Collections.Generic;
using System.Text;

static class SelfTest
{
    // Mỗi ca ghi một dòng PASS/FAIL; không dừng ở ca đầu tiên sai để thấy hết lỗi một lần.
    static readonly StringBuilder report = new StringBuilder();
    static int failed;

    static void Check(string id, bool ok, string detail)
    {
        report.AppendLine((ok ? "PASS " : "FAIL ") + id + "  " + detail);
        if (!ok) failed++;
    }

    static void Same(string id, string actual, string expected)
    {
        Check(id, actual == expected, "nhận '" + actual + "', mong '" + expected + "'");
    }

    // Trả về true nếu tất cả ca PASS.
    public static bool Run(out string text)
    {
        report.Clear(); failed = 0;
        StatCases(); CfgCases(); BuildCases(); PcFrameCases(); BaudCases(); IerCases(); LatchCases(); ParseCases(); CommandCases(); SimCases(); EchoCases(); StageCases(); LogCases();
        report.AppendLine(failed == 0 ? "TỔNG: PASS" : "TỔNG: FAIL " + failed + " ca");
        text = report.ToString();
        return failed == 0;
    }

    static void StatCases()
    {
        Same("S1", IpStatus.DecodeStat(0x00), "");
        Same("S2", IpStatus.DecodeStat(0x83), "tx_done, rx_done, overrun");
        Same("S3", IpStatus.DecodeStat(0x47), "tx_done, rx_done, parity_err, frame_err");
        Same("S4", IpStatus.DecodeStat(0x31), "tx_done, tx_dis, rx_dis");
    }

    static void CfgCases()
    {
        Same("C1", IpStatus.DecodeCfg(0x00), "5N1");
        Same("C2", IpStatus.DecodeCfg(0x03), "8N1");
        Same("C3", IpStatus.DecodeCfg(0x07), "8N2");
        Same("C4", IpStatus.DecodeCfg(0x1B), "8E1");
        Same("C5", IpStatus.DecodeCfg(0x0B), "8O1");
        Same("C6", IpStatus.DecodeCfg(0x63), "8N1 tx_dis rx_dis");
    }

    // Tạo CFG / BAUD từ các ô chọn trên app (chiều ngược của DecodeCfg / BaudRate).
    static void BuildCases()
    {
        Check("F1", IpStatus.BuildCfg(8, 'N', 1) == 0x03, "8N1 -> 0x" + IpStatus.BuildCfg(8, 'N', 1).ToString("X2"));
        Check("F2", IpStatus.BuildCfg(8, 'E', 1) == 0x1B, "8E1 -> 0x" + IpStatus.BuildCfg(8, 'E', 1).ToString("X2"));
        Check("F3", IpStatus.BuildCfg(7, 'O', 2) == 0x0E, "7O2 -> 0x" + IpStatus.BuildCfg(7, 'O', 2).ToString("X2"));
        Check("F4", IpStatus.BuildCfg(5, 'N', 1) == 0x00, "5N1 -> 0x" + IpStatus.BuildCfg(5, 'N', 1).ToString("X2"));
        int[][] baud = { new[] { 115200, 0x900D }, new[] { 230400, 0xD006 }, new[] { 460800, 0x6003 },
                         new[] { 921600, 0xB001 }, new[] { 9600, 0xC0A2 } };
        for (int i = 0; i < baud.Length; i++)
            Check("R" + (i + 1), IpStatus.BaudValue(baud[i][0]) == baud[i][1],
                  baud[i][0] + " -> 0x" + IpStatus.BaudValue(baud[i][0]).ToString("X4") + ", mong 0x" + baud[i][1].ToString("X4"));
    }

    // Khung PC: Windows SerialPort không mở được 5 bit + 2 stop; app phải báo trước thay vì để lỗi khó hiểu.
    static void PcFrameCases()
    {
        Check("W1", IpStatus.PcFrameError(5, 2) != null, "5 bit + 2 stop phải bị từ chối");
        Check("W2", IpStatus.PcFrameError(8, 2) == null, "8 bit + 2 stop hợp lệ");
        Check("W3", IpStatus.PcFrameError(5, 1) == null, "5 bit + 1 stop hợp lệ");
    }

    static void BaudCases()
    {
        Check("B1", IpStatus.BaudRate(0x900D) == 115207, "0x900D -> " + IpStatus.BaudRate(0x900D));
        Check("B2", IpStatus.BaudRate(0x200E) == 110619, "0x200E -> " + IpStatus.BaudRate(0x200E));
        Check("B3", IpStatus.BaudRate(0x0001) == 1562500, "0x0001 -> " + IpStatus.BaudRate(0x0001));
        Check("B4", IpStatus.BaudRate(0x9000) == null, "0x9000 (div_int = 0) phải không hợp lệ");

        // Ô baud tự nhập: "0x…" = giá trị thanh ghi BAUD; số thập phân = tốc độ baud (app đổi ra BAUD).
        string err;
        Check("B5", IpStatus.ParseBaudInput("0x500D", out err) == 0x500D && err == null, "0x500D -> thanh ghi 0x500D");
        Check("B6", IpStatus.ParseBaudInput(" 117371 ", out err) == 0x500D && err == null, "117371 baud -> 213 chu kỳ = 0x500D");
        Check("B7", IpStatus.ParseBaudInput("", out err) == null && err == null, "ô trống -> null, không lỗi (dùng cột chuẩn)");
        Check("B8", IpStatus.ParseBaudInput("abc", out err) == null && err != null, "abc -> báo lỗi");
        Check("B9", IpStatus.ParseBaudInput("0x9000", out err) == 0x9000 && err == null, "0x9000 vẫn cho ghi (để thử E5, IP tự từ chối)");
        Check("B10", IpStatus.ParseBaudInput("100", out err) == null && err != null, "100 baud -> báo lỗi (div_int > 4095)");
        Check("B11", IpStatus.ParseBaudInput("0x1FFFF", out err) == null && err != null, "0x1FFFF -> báo lỗi (quá 16 bit)");
    }

    // Đèn lỗi giữ đến khi bấm Xoá: cờ lỗi trong IP bị xoá ngay khi Nios đọc RXDATA nên dễ bị bỏ lỡ.
    static void LatchCases()
    {
        int l = IpStatus.LatchErrors(IpStatus.LatchErrors(0, 0x83), 0x01);
        Check("G1", l == 0x80, "0x83 rồi 0x01 -> giữ 0x" + l.ToString("X2"));
        int g = IpStatus.LatchErrors(0, 0x47);
        Check("G2", g == 0x44, "0x47 -> 0x" + g.ToString("X2") + " (chỉ cờ lỗi)");
        int c = IpStatus.LatchCounters(0, new[] { 0, 0, 0, 0, 0, 0 }, new[] { 2, 2, 1, 0, 3, 0 });
        Check("G3", c == 0x84, "đếm parity, overrun tăng -> 0x" + c.ToString("X2"));
    }

    static void IerCases()
    {
        Same("I1", IpStatus.DecodeIer(0x07), "tx_done_ie, rx_done_ie, err_ie");
        Same("I2", IpStatus.DecodeIer(0x02), "rx_done_ie");
    }

    const string Full = "ST stat=83 rx=41 cfg=1B baud=900D ier=7 pin=1101 b6=00 n=C/B/1/0/2/0";   // bộ đếm là hex (C = 12)

    static void ParseCases()
    {
        string error;
        var s = IpStatus.ParseStatus(Full, out error);
        Check("P1", s != null && s.Stat == 0x83 && s.Rx == 0x41 && s.Cfg == 0x1B && s.Baud == 0x900D && s.Ier == 7
                    && s.Pins == "1101" && s.B6 == 0 && string.Join("/", s.Counters) == "12/11/1/0/2/0",
              "dòng đầy đủ" + (error == null ? "" : ": " + error));
        Check("P2", IpStatus.ParseStatus(Full.Replace("baud=900D ", ""), out error) == null && error != null,
              "thiếu baud phải báo lỗi: " + error);
        Check("P3", IpStatus.ParseStatus(Full.Replace("stat=83", "stat=ZZ"), out error) == null && error != null,
              "hex sai phải báo lỗi: " + error);
        Check("P4", IpStatus.ParseStatus(Full + " foo=1", out error) != null, "khóa lạ được bỏ qua");
        Check("P5", IpStatus.ParseStatus("EV parity error", out error) == null && error == null,
              "dòng EV không phải trạng thái, cũng không phải lỗi");
        var b = IpStatus.ParseStatus(Full.Replace("b6=00", "b6=03"), out error);
        Check("P6", b != null && b.Pslverr && b.CmdErr, "b6=03 -> pslverr và cmd_err");
        var h1 = IpStatus.ParseStatus(Full + " hold=1", out error);
        var h0 = IpStatus.ParseStatus(Full, out error);
        Check("P7", h1 != null && h1.Hold && h0 != null && !h0.Hold, "hold=1 -> Hold; thiếu hold -> không Hold");
        var d = IpStatus.ParseStatus(Full + " mis=3 tmax=3D drop=0", out error);
        Check("P8", d != null && d.Mis == 3 && d.Tmax == 61 && d.Drop == 0, "mis=3 tmax=3D drop=0 (hex) -> 3, 61, 0");
        var big = IpStatus.ParseStatus(Full.Replace("n=C/B/1/0/2/0", "n=FA0/FA0/0/0/0/0"), out error);
        Check("P11", big != null && big.Counters[0] == 4000, "n=FA0 (hex) -> 4000");
        var sl = IpStatus.ParseStatus(Full + " mis=0 tmax=3D drop=0 tslow=177", out error);
        Check("P12", sl != null && sl.Tslow == 375 && h0 != null && h0.Tslow == null, "tslow=177 (hex) -> 375; thiếu -> null");
        Check("P9", h0 != null && h0.Mis == null && h0.Tmax == null && h0.Drop == null, "firmware cũ: mis/tmax/drop = null");
        Check("P10", IpStatus.ParseStatus(Full + " mis=x", out error) == null && error != null, "mis=x -> báo lỗi");
        double? t1 = IpStatus.CharTimeUs(0x03, 0x900D), t2 = IpStatus.CharTimeUs(0x1B, 0xC0A2);
        Check("T1", t1.HasValue && Math.Abs(t1.Value - 86.8) < 0.01, "8N1 0x900D -> " + t1 + " µs");
        Check("T2", t2.HasValue && Math.Abs(t2.Value - 1145.76) < 0.01, "8E1 0xC0A2 -> " + t2 + " µs");
        Check("T3", IpStatus.CharTimeUs(0x03, 0x9000) == null, "div_int = 0 -> null");
    }

    // Chặng 1 (IP→CPU) / chặng 2 (CPU→PC): sum= và tspi= từ STM32 + báo cáo chênh lệch từ mốc Xoá.
    // Dùng mã SG vì K1–K4 đã là ca lệnh.
    static void StageCases()
    {
        string error;
        const string Base = "ST stat=03 rx=41 cfg=03 baud=900D ier=4 pin=1000 b6=00 n=1/1/0/0/0/0";
        var a = IpStatus.ParseStatus(Base + " tspi=18 sum=83", out error);
        Check("SG1", a != null && a.Sum == 0x83 && a.Tspi == 0x18, "sum=83 tspi=18 (hex)" + (error == null ? "" : ": " + error));
        var f = IpStatus.ParseStatus(Base + " tspi=18 sum=FFFFFFFF", out error);
        Check("SG2", f != null && f.Sum.HasValue && (uint)f.Sum.Value == 0xFFFFFFFF, "sum=FFFFFFFF giữ đủ 32 bit" + (error == null ? "" : ": " + error));
        var o = IpStatus.ParseStatus(Base, out error);
        Check("SG3", o != null && o.Sum == null && o.Tspi == null, "firmware cũ: Sum/Tspi = null");
        Same("SG4", IpStatus.StageReport(400, 0x1234, 400, 0x1234, 400, 400), "IP→CPU: 400/400 (100 %) | CPU→PC: 400/400");
        Same("SG5", IpStatus.StageReport(400, 0x1234, 380, 0x1000, 380, 380), "IP→CPU: 380/400 (mất 20) | CPU→PC: 380/380");
        Same("SG6", IpStatus.StageReport(400, 0x1234, 400, 0x1234, 400, 390), "IP→CPU: 400/400 (100 %) | CPU→PC: 390/400 (mất 10)");
        Same("SG7", IpStatus.StageReport(400, 0x1234, 400, 0x1000, 400, 400), "IP→CPU: 400/400 (sai nội dung) | CPU→PC: 400/400");
        // SG8-SG10: ghép chữ từ dòng ST + mốc Xoá (n=45 hex = 69, mốc 65); sum lệch mod 2^32 (mốc FFFFFFFE, gửi 4 byte tổng 0x10 -> sum hiện 0x0E).
        var st = IpStatus.ParseStatus("ST stat=03 rx=41 cfg=03 baud=900D ier=4 pin=1000 b6=00 n=45/45/0/0/0/0 tspi=18 sum=E", out error);
        Same("SG8", IpStatus.StageText(st, 4, 0x10, 65, unchecked((int)0xFFFFFFFE), 65, 4), "IP→CPU: 4/4 (100 %) | CPU→PC: 4/4 | tspi 24 µs");
        Same("SG9", IpStatus.StageText(o, 4, 0x10, 0, 0, 0, 4), "Chặng: — (dòng ST không có sum=, firmware cũ)");
        Same("SG10", IpStatus.StageText(null, 4, 0x10, 0, 0, 0, 4), "Chặng: — (chưa có dòng ST)");
    }

    static void CommandCases()
    {
        Same("K1", IpStatus.CfgCommand(0x1B), "CFG 1B");
        Same("K2", IpStatus.EchoCommand(false), "ECHO 0");
        Same("K3", IpStatus.BaudCommand(0x900D), "BAUD 900D");
        Same("K4", IpStatus.HoldCommand(true), "HOLD 1");
    }

    // Gói TCP tới board_sim (firmware/sim/TESTPLAN.md): 'D' b | 'F' baud(4, LE) cfg flow | 'R' on; về: 'D' b | 'C' on.
    static void SimCases()
    {
        Same("M1", BitConverter.ToString(SimProto.Frame(115200, 0x03, true)), "46-00-C2-01-00-03-01");
        Same("M2", BitConverter.ToString(SimProto.Data(Bytes("AB"))), "44-41-44-42");
        Same("M3", BitConverter.ToString(SimProto.Rts(false)), "52-00");
        var d = new SimDecoder();
        d.Feed(new byte[] { 0x44 }, 1);                       // gói 'D' bị cắt đôi
        d.Feed(new byte[] { 0x41, 0x43, 0x00, 0x44 }, 4);
        d.Feed(new byte[] { 0x42, 0x43, 0x01 }, 3);
        Check("M4", Encoding.ASCII.GetString(d.TakeData()) == "AB" && d.Cts, "tách gói cắt đôi: dữ liệu AB, CTS cuối = 1");
    }

    static void EchoCases()
    {
        var e = new EchoChecker(); e.Sent(Bytes("AB")); e.Received(Bytes("AB"));
        Check("E1", e.Match == 2 && e.Mismatch == 0 && e.Pending == 0, e.Summary());
        e = new EchoChecker(); e.Sent(Bytes("AB")); e.Received(Bytes("AC"));
        Check("E2", e.Match == 1 && e.Mismatch == 1, e.Summary());
        e = new EchoChecker(); e.Sent(Bytes("ABC")); e.Received(Bytes("A"));
        Check("E3", e.Match == 1 && e.Pending == 2, e.Summary());
        e = new EchoChecker(); e.Received(Bytes("X"));
        Check("E4", e.Extra == 1, e.Summary());
        e = new EchoChecker(); e.Sent(Bytes("AB")); e.Received(Bytes("A")); e.Reset();
        Check("E5", e.Match == 0 && e.Mismatch == 0 && e.Pending == 0 && e.Extra == 0, "sau Reset: " + e.Summary());
    }

    static byte[] Bytes(string s) { return Encoding.ASCII.GetBytes(s); }

    // Lệnh LOG: dòng "LG <idx> <hex>" / "LG END <n>" (hex) và so payload CPU nhận với byte app đã gửi từ mốc Xoá.
    static void LogCases()
    {
        int idx, end; byte[] data;
        bool ok = IpStatus.ParseLog("LG 2C 48656C", out idx, out data, out end);
        Check("LGA1", ok && idx == 0x2C && end == -1 && data.Length == 3 && data[0] == 0x48 && data[2] == 0x6C, "dòng dữ liệu: idx 2C, 3 byte");
        ok = IpStatus.ParseLog("LG END 12C", out idx, out data, out end);
        Check("LGA2", ok && end == 0x12C && data == null, "dòng kết thúc: n = 12C");
        Check("LGA3", !IpStatus.ParseLog("LG 2C 4865Z", out idx, out data, out end) && !IpStatus.ParseLog("ST stat=01", out idx, out data, out end), "hex sai / không phải LG -> false");
        var sentB = new byte[] { 0x41, 0x42, 0x43, 0x44 };
        var got = new SortedDictionary<int, byte> { { 10, 0x41 }, { 11, 0x42 }, { 12, 0x43 }, { 13, 0x44 } };
        Same("LGA4", IpStatus.LogCompare(sentB, 10, got), "LOG: khớp 4/4");
        got[12] = 0x58;
        Same("LGA5", IpStatus.LogCompare(sentB, 10, got), "LOG: lệch tại byte 2: gửi 0x43 nhận 0x58");
        got[12] = 0x43; got[9] = 0x00; got[14] = 0x00;
        Same("LGA6", IpStatus.LogCompare(sentB, 10, got), "LOG: khớp 4/4 (ngoài vùng đã gửi: 2)");
        Same("LGA7", IpStatus.LogCompare(sentB, 10, new SortedDictionary<int, byte>()), "LOG: không có byte để so");
    }
}
