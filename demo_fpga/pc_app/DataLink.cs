// Kênh dữ liệu UART của app: COM thật (board 1) hoặc TCP tới board_sim.exe (giả lập 2 board).
// App chỉ dùng IDataLink, nên phần gửi/nhận/đèn CTS không cần biết đang nói với board thật hay giả lập.
using System;
using System.Collections.Generic;
using System.IO.Ports;
using System.Net.Sockets;

interface IDataLink : IDisposable
{
    void Write(byte[] data);
    byte[] ReadAvailable();          // byte đã về (có thể rỗng), không chặn
    bool Cts { get; }                // PC CTS = rts_n của IP đảo: true = IP còn chỗ
    bool Rts { set; }                // PC RTS -> cts_n của IP (chỉ khi không bắt tay)
}

sealed class ComLink : IDataLink
{
    readonly SerialPort p;
    public ComLink(SerialPort port) { p = port; }
    public void Write(byte[] d) { p.Write(d, 0, d.Length); }
    public byte[] ReadAvailable()
    {
        int n = p.BytesToRead;
        if (n == 0) return new byte[0];
        var buf = new byte[n]; n = p.Read(buf, 0, n);
        Array.Resize(ref buf, n); return buf;
    }
    public bool Cts { get { return p.CtsHolding; } }
    public bool Rts { set { p.RtsEnable = value; } }
    public void Dispose() { p.Dispose(); }
}

// Mã hoá gói gửi board_sim (xem firmware/sim/TESTPLAN.md).
static class SimProto
{
    public static byte[] Frame(int baud, int cfg, bool flow)
    {
        return new byte[] { (byte)'F', (byte)baud, (byte)(baud >> 8), (byte)(baud >> 16), (byte)(baud >> 24), (byte)cfg, (byte)(flow ? 1 : 0) };
    }
    public static byte[] Data(byte[] d)
    {
        var r = new byte[d.Length * 2];
        for (int i = 0; i < d.Length; i++) { r[2 * i] = (byte)'D'; r[2 * i + 1] = d[i]; }
        return r;
    }
    public static byte[] Rts(bool on) { return new byte[] { (byte)'R', (byte)(on ? 1 : 0) }; }
}

// Tách gói board_sim -> app ('D' b, 'C' on). Gói 2 byte có thể bị TCP cắt đôi nên giữ lại nửa gói.
sealed class SimDecoder
{
    readonly List<byte> data = new List<byte>();
    int half = -1;
    public bool Cts = true;
    public void Feed(byte[] buf, int n)
    {
        for (int i = 0; i < n; i++)
        {
            if (half < 0) { half = buf[i]; continue; }
            if (half == 'D') data.Add(buf[i]);
            else if (half == 'C') Cts = buf[i] != 0;
            half = -1;
        }
    }
    public byte[] TakeData() { var r = data.ToArray(); data.Clear(); return r; }
}

sealed class SimLink : IDataLink
{
    readonly TcpClient c;
    readonly NetworkStream s;
    readonly SimDecoder dec = new SimDecoder();
    readonly bool flow;

    // board_sim phải đang chạy (bấm "Kết nối Nios" trước) thì mới có cổng TCP để nối.
    public SimLink(int port, int baud, int cfg, bool flow, bool rts)
    {
        this.flow = flow;
        c = new TcpClient(); c.NoDelay = true;
        c.Connect("127.0.0.1", port);
        s = c.GetStream();
        Send(SimProto.Frame(baud, cfg, flow));
        Send(SimProto.Rts(rts));
    }
    void Send(byte[] b) { s.Write(b, 0, b.Length); }
    public void Write(byte[] d) { Send(SimProto.Data(d)); }
    public byte[] ReadAvailable()
    {
        var buf = new byte[4096];
        while (c.Available > 0) { int n = s.Read(buf, 0, buf.Length); dec.Feed(buf, n); }
        return dec.TakeData();
    }
    public bool Cts { get { return dec.Cts; } }
    public bool Rts { set { if (!flow) Send(SimProto.Rts(value)); } }
    public void Dispose() { c.Close(); }
}
