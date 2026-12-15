// App PC demo IP UART trên 2 board DE2-115.
// Kênh dữ liệu: COM (RS-232) <-> FPGA1 (IP UART).  Kênh trạng thái: juart-terminal (JTAG UART) <-> Nios V trên FPGA2.
// Phần terminal theo app UartConsole.cs của nhóm; phần mới là khung "Trạng thái IP" và EchoChecker.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Ports;
using System.Linq;
using System.Text.RegularExpressions;
using System.Text;
using System.Windows.Forms;

public sealed class UartDemoApp : Form
{
    // ---------- Kênh dữ liệu (COM) ----------
    readonly ComboBox port = Box(new string[0], "", 120);
    readonly ComboBox baud = Box(new[] { "9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600" }, "115200", 90);
    // Khung bên PC chọn từng phần, giống khung "Cấu hình IP trên FPGA" bên phải.
    readonly ComboBox pcBits = Box(new[] { "5", "6", "7", "8" }, "8", 50);
    readonly ComboBox pcParity = Box(new[] { "None", "Odd", "Even" }, "None", 70);
    readonly ComboBox pcStop = Box(new[] { "1", "2" }, "1", 50);
    readonly Button sameAsFpga = new Button { Text = "Giống FPGA", AutoSize = true };
    readonly CheckBox pcRts = new CheckBox { Text = "PC RTS (-> cts_n IP)", Checked = true, AutoSize = true };
    // Bật: driver COM tự dừng gửi khi CTS tắt (= rts_n IP = 1, IP đầy) và tự lái RTS (REQ-FC-01..04).
    // Tắt: PC gửi bất chấp rts_n, RTS do ô "PC RTS" lái tay (để demo chặn phát).
    readonly CheckBox pcFlow = new CheckBox { Text = "Bắt tay RTS/CTS", AutoSize = true };
    readonly Button connect = new Button { Text = "Kết nối COM", AutoSize = true };
    readonly Label ctsLabel = new Label { Text = "PC CTS (<- rts_n IP): —", AutoSize = true };
    readonly TextBox entry = new TextBox { Width = 330 };
    readonly Button send = new Button { Text = "Gửi", AutoSize = true };
    readonly Button clearLog = new Button { Text = "Xoá", AutoSize = true };   // xoá TX/RX/Sự kiện + đếm Echo, không ngắt kết nối
    readonly RichTextBox tx = Log(Color.RoyalBlue), rx = Log(Color.DarkGreen), events = Log(Color.Black);
    readonly Label echoLabel = new Label { Text = "Echo: —", AutoSize = true };
    IDataLink serial;     // COM thật hoặc TCP tới board_sim (cùng giao diện)
    readonly EchoChecker echo = new EchoChecker();
    int latchedErrors;   // cờ lỗi đã từng thấy (giữ đèn đỏ tới khi bấm Xoá)
    int[] lastCounters;  // bộ đếm của dòng ST trước, để biết lỗi mới

    // ---------- Kênh trạng thái (JTAG UART) ----------
    const string DefaultJuart = @"D:\APP\Quartus\24.1std\quartus\bin64\juart-terminal.exe";
    readonly TextBox juartPath = new TextBox { Width = 250, Text = DefaultJuart };
    readonly Button jtag = new Button { Text = "Kết nối CPU", AutoSize = true };
    readonly Label[] statLeds = IpStatus.StatBits.Select(Led).ToArray();
    readonly Label[] pinLeds = new[] { "tx_done", "rx_done", "parity_err", "irq" }.Select(Led).ToArray();
    readonly Label regs = new Label { AutoSize = true, Font = new Font("Consolas", 11), Text = "Chưa có dòng ST nào" };
    // Cấu hình IP trên FPGA: chọn từng phần, app tự ghép thành CFG và BAUD (xem BuildCfg, BaudValue).
    readonly ComboBox fpgaBits = Box(new[] { "5", "6", "7", "8" }, "8", 50);
    readonly ComboBox fpgaParity = Box(new[] { "None", "Odd", "Even" }, "None", 70);
    readonly ComboBox fpgaStop = Box(new[] { "1", "2" }, "1", 50);
    readonly ComboBox fpgaBaud = Box(new[] { "9600", "19200", "38400", "57600", "115200", "230400", "460800", "921600" }, "115200", 85);
    // Cột 2: baud tự nhập (số baud hoặc thanh ghi 0x…), để thử dung sai / lỗi E5 ngay trên app. Có chữ thì ưu tiên ô này.
    readonly TextBox fpgaBaudCustom = new TextBox { Width = 80 };
    readonly Label fpgaPreview = new Label { AutoSize = true, ForeColor = Color.DimGray };
    readonly CheckBox echoOn = new CheckBox { Text = "CPU echo", Checked = true, AutoSize = true };
    // HOLD: Nios ngừng đọc RXDATA để IP đầy rồi báo overrun (demo). Cũng bật được bằng SW2 board 2.
    readonly CheckBox holdOn = new CheckBox { Text = "Tạm dừng đọc (HOLD)", AutoSize = true };
    readonly Label holdLabel = new Label { AutoSize = true, Text = "HOLD: —" };
    // Chẩn đoán khi mất byte: dây (mis), CPU (tmax), hàng đợi echo (drop). Đỏ = nguyên nhân nằm ở đó.
    readonly Label diagLabel = new Label { AutoSize = true, Text = "Chẩn đoán: —", Font = new Font("Consolas", 10) };
    Process juart;
    // Kênh trạng thái qua COM (USB CDC của Blue Pill): thay juart-terminal khi ô đường dẫn là "COMn".
    SerialPort statusPort; string statusBuf = "";
    // Chặng mất byte: PC đếm gửi/nhận, mốc lấy từ dòng ST lúc bấm Xoá (xem StageText).
    int sent, echoGot, baseRx, baseSum, baseEcho; uint sentSum; StatusLine lastStat;
    // LOG: byte app gửi từ mốc Xoá (tối đa 64 KB) và byte CPU báo đã nhận, theo số thứ tự tuyệt đối.
    readonly List<byte> sentBytes = new List<byte>();
    readonly SortedDictionary<int, byte> logGot = new SortedDictionary<int, byte>();
    readonly Label stageLabel = new Label { AutoSize = true, Text = "Chặng: —", Font = new Font("Consolas", 10) };

    readonly Timer timer = new Timer { Interval = 40 };

    static ComboBox Box(string[] values, string initial, int width)
    {
        var b = new ComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = width };
        b.Items.AddRange(values); if (values.Contains(initial)) b.SelectedItem = initial; return b;
    }
    static RichTextBox Log(Color c)
    {
        return new RichTextBox { Dock = DockStyle.Fill, ReadOnly = true, BackColor = Color.White, ForeColor = c, Font = new Font("Consolas", 10) };
    }
    // "Đèn": nhãn có nền đổi màu. Xám = 0, xanh = 1.
    static Label Led(string name)
    {
        return new Label { Text = name, AutoSize = false, Width = 105, Height = 26, TextAlign = ContentAlignment.MiddleCenter,
                           BackColor = Color.Gainsboro, Margin = new Padding(2) };
    }
    static void SetLed(Label led, bool on, bool isError)
    {
        led.BackColor = !on ? Color.Gainsboro : isError ? Color.IndianRed : Color.MediumSeaGreen;
        led.ForeColor = on ? Color.White : Color.Black;
    }
    static void Append(RichTextBox box, string text)
    {
        if (box.TextLength > 250000) box.Clear();
        box.AppendText(DateTime.Now.ToString("HH:mm:ss.fff") + "  " + text + Environment.NewLine);
        box.SelectionStart = box.TextLength; box.ScrollToCaret();
    }
    static FlowLayoutPanel Row(params Control[] items)
    {
        var p = new FlowLayoutPanel { AutoSize = true, WrapContents = true, MaximumSize = new Size(470, 0) };   // giới hạn rộng để đèn xuống dòng 4 cái/hàng
        p.Controls.AddRange(items); return p;
    }

    public UartDemoApp()
    {
        Text = "UART IP Demo — DE2-115 x2"; Size = new Size(1150, 780); WindowState = FormWindowState.Maximized;   // màn hình laptop có scale DPI: mở toàn màn hình để không bị cắt khung phải Font = new Font("Segoe UI", 10);
        StartPosition = FormStartPosition.CenterScreen;
        Controls.Add(BuildLayout());
        WireEvents();
        FindPorts();
        Append(events, "Kênh dữ liệu: COM tới FPGA1. Kênh trạng thái: juart-terminal tới CPU Nios V (FPGA2).");
    }

    // Bố cục: trái = terminal COM (như app cũ), phải = khung trạng thái IP; dưới = log sự kiện.
    Control BuildLayout()
    {
        var root = new TableLayoutPanel { Dock = DockStyle.Fill, Padding = new Padding(10), ColumnCount = 2, RowCount = 2 };
        root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 55)); root.ColumnStyles.Add(new ColumnStyle(SizeType.Percent, 45));
        root.RowStyles.Add(new RowStyle(SizeType.Percent, 75)); root.RowStyles.Add(new RowStyle(SizeType.Percent, 25));

        var left = new TableLayoutPanel { Dock = DockStyle.Fill, RowCount = 4 };
        left.RowStyles.Add(new RowStyle(SizeType.AutoSize)); left.RowStyles.Add(new RowStyle(SizeType.Percent, 50));
        left.RowStyles.Add(new RowStyle(SizeType.Percent, 50)); left.RowStyles.Add(new RowStyle(SizeType.AutoSize));
        var pcHead = new FlowLayoutPanel { FlowDirection = FlowDirection.TopDown, AutoSize = true, WrapContents = false };
        pcHead.Controls.Add(Wide(new Label { Text = "COM", AutoSize = true }, port, new Label { Text = "Baud", AutoSize = true }, baud,
                                 new Label { Text = "Data", AutoSize = true }, pcBits, new Label { Text = "Parity", AutoSize = true }, pcParity,
                                 new Label { Text = "Stop", AutoSize = true }, pcStop));
        pcHead.Controls.Add(Wide(connect, sameAsFpga, pcFlow, pcRts, ctsLabel));
        left.Controls.Add(pcHead, 0, 0);
        left.Controls.Add(Group("TX — PC gửi tới FPGA1", tx), 0, 1);
        left.Controls.Add(Group("RX — FPGA1 gửi về PC", rx), 0, 2);
        left.Controls.Add(Row(entry, send, clearLog, echoLabel), 0, 3);

        var right = new FlowLayoutPanel { Dock = DockStyle.Fill, FlowDirection = FlowDirection.TopDown, WrapContents = false, AutoScroll = true };
        right.Controls.Add(Row(new Label { Text = "juart-terminal", AutoSize = true }, juartPath, jtag));
        right.Controls.Add(new Label { Text = "STAT (đọc qua SPI)", AutoSize = true, Font = new Font(Font, FontStyle.Bold) });
        right.Controls.Add(Row(statLeds));
        right.Controls.Add(new Label { Text = "4 chân GPIO (đọc trực tiếp)", AutoSize = true, Font = new Font(Font, FontStyle.Bold) });
        right.Controls.Add(Row(pinLeds));
        right.Controls.Add(regs);
        right.Controls.Add(new Label { Text = "Cấu hình IP trên FPGA", AutoSize = true, Font = new Font(Font, FontStyle.Bold) });
        var apply = new Button { Text = "Ghi lên FPGA", AutoSize = true }; var dump = new Button { Text = "Đọc lại (DUMP)", AutoSize = true }; var logBtn = new Button { Text = "Đọc LOG", AutoSize = true };
        foreach (var box in new[] { fpgaBits, fpgaParity, fpgaStop, fpgaBaud }) box.SelectedIndexChanged += (s, e) => UpdatePreview();
        apply.Click += (s, e) => ApplyFpgaConfig();
        dump.Click += (s, e) => SendNios(IpStatus.DumpCommand);
        logBtn.Click += (s, e) => { logGot.Clear(); SendNios("LOG"); };   // xem đúng byte CPU nhận, không qua echo
        echoOn.CheckedChanged += (s, e) => SendNios(IpStatus.EchoCommand(echoOn.Checked));
        holdOn.CheckedChanged += (s, e) => SendNios(IpStatus.HoldCommand(holdOn.Checked));
        right.Controls.Add(Row(new Label { Text = "Data", AutoSize = true }, fpgaBits, new Label { Text = "Parity", AutoSize = true }, fpgaParity,
                               new Label { Text = "Stop", AutoSize = true }, fpgaStop));
        right.Controls.Add(Row(new Label { Text = "Baud chuẩn", AutoSize = true }, fpgaBaud,
                               new Label { Text = "hoặc tự nhập", AutoSize = true }, fpgaBaudCustom, apply));
        fpgaBaudCustom.TextChanged += (s, e) => UpdatePreview();
        right.Controls.Add(fpgaPreview);
        right.Controls.Add(Row(echoOn, holdOn, dump, logBtn));
        right.Controls.Add(holdLabel);
        right.Controls.Add(diagLabel);
        right.Controls.Add(stageLabel);
        UpdatePreview();

        root.Controls.Add(left, 0, 0); root.Controls.Add(right, 1, 0);
        var ev = Group("Sự kiện / dòng thô từ CPU", events); root.Controls.Add(ev, 0, 1); root.SetColumnSpan(ev, 2);
        return root;
    }
    // Hàng ngang không giới hạn rộng (Row giới hạn 470 px cho khung phải).
    static FlowLayoutPanel Wide(params Control[] items)
    {
        var p = new FlowLayoutPanel { AutoSize = true, WrapContents = false }; p.Controls.AddRange(items); return p;
    }
    static GroupBox Group(string title, Control c) { var g = new GroupBox { Text = title, Dock = DockStyle.Fill }; g.Controls.Add(c); return g; }

    void WireEvents()
    {
        connect.Click += (s, e) => ToggleCom();
        sameAsFpga.Click += (s, e) => CopyFpgaFrame();
        send.Click += (s, e) => Transmit();
        clearLog.Click += (s, e) => { tx.Clear(); rx.Clear(); events.Clear(); echo.Reset(); echoLabel.Text = "Echo: " + echo.Summary();
            ResetStages(); latchedErrors = 0; foreach (var i in new[] { 2, 6, 7 }) SetLed(statLeds[i], false, true); };
        entry.KeyDown += (s, e) => { if (e.KeyCode == Keys.Enter) { e.SuppressKeyPress = true; Transmit(); } };
        pcRts.CheckedChanged += (s, e) => { if (serial != null && !pcFlow.Checked) serial.Rts = pcRts.Checked; };
        jtag.Click += (s, e) => ToggleJuart();
        port.SelectedIndexChanged += (s, e) => OnPortChanged();
        timer.Tick += (s, e) => PollCom(); timer.Start();
        FormClosing += (s, e) => { CloseCom(); StopJuart(); };
    }

    // ================= Kênh dữ liệu (COM) =================
    void FindPorts()
    {
        var names = SerialPort.GetPortNames().OrderBy(x => x.Length).ThenBy(x => x).ToArray();
        port.Items.Clear(); port.Items.AddRange(names); port.Items.Add(SimPort);   // SIM luôn có, để thử không cần board
        port.SelectedIndex = 0;
    }

    // Giả lập 2 board: board_sim.exe thay juart-terminal (kênh Nios) và mở TCP thay COM (kênh UART).
    const string SimPort = "SIM (giả lập)";
    const int SimTcpPort = 5000;
    static readonly string SimExe = Path.GetFullPath(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, @"..\fpga2_nios\firmware\sim\board_sim.exe"));
    // Chọn SIM thì đổi đường dẫn kênh Nios sang board_sim; chọn lại COM thật thì trả juart-terminal.
    void OnPortChanged()
    {
        if (port.Text == SimPort && File.Exists(SimExe)) juartPath.Text = SimExe;
        else if (port.Text != SimPort && juartPath.Text == SimExe) juartPath.Text = DefaultJuart;
    }

    // Handshake = None: RTS do người dùng bật/tắt để demo cts_n của IP; CTS chỉ đọc để thấy rts_n của IP.
    void ToggleCom()
    {
        if (serial != null) { CloseCom(); return; }
        if (port.SelectedItem == null) { FindPorts(); Append(events, "Không thấy cổng COM."); return; }
        int bits = int.Parse(pcBits.Text), stop = int.Parse(pcStop.Text);
        string bad = IpStatus.PcFrameError(bits, stop);
        if (bad != null) { Append(events, bad); return; }   // báo trước, khỏi để Windows ném lỗi khó hiểu
        string f = IpStatus.DecodeCfg(IpStatus.BuildCfg(bits, pcParity.Text[0], stop));   // ví dụ "8N1", dùng để ghi log
        if (port.Text == SimPort)
        {
            try
            {
                serial = new SimLink(SimTcpPort, int.Parse(baud.Text), IpStatus.BuildCfg(bits, pcParity.Text[0], stop), pcFlow.Checked, pcRts.Checked);
                echo.Reset(); connect.Text = "Ngắt COM"; LockPcFrame(true);
                Append(events, "SIM mở: TCP " + SimTcpPort + " " + baud.Text + " " + f + (pcFlow.Checked ? " | bắt tay RTS/CTS" : " | không bắt tay"));
            }
            catch (Exception e) { Append(events, "Không nối được board_sim (bấm Kết nối CPU trước): " + e.Message); }
            return;
        }
        var p = new SerialPort(port.Text, int.Parse(baud.Text),
            pcParity.Text == "Even" ? Parity.Even : pcParity.Text == "Odd" ? Parity.Odd : Parity.None,
            bits, stop == 2 ? StopBits.Two : StopBits.One);
        // Có bắt tay: driver giữ RTS, không được ghi RtsEnable. Không bắt tay: RTS theo ô tick.
        // Lưu ý: driver CH340 3.5.2019.1 bỏ qua CTS (đo 15/12) — bắt tay chỉ có tác dụng với driver hỗ trợ.
        p.Handshake = pcFlow.Checked ? Handshake.RequestToSend : Handshake.None;
        if (!pcFlow.Checked) p.RtsEnable = pcRts.Checked;
        p.ReadTimeout = 100; p.WriteTimeout = 1000;
        try { p.Open(); serial = new ComLink(p); echo.Reset(); connect.Text = "Ngắt COM"; LockPcFrame(true); Append(events, "COM mở: " + port.Text + " " + baud.Text + " " + f + (pcFlow.Checked ? " | bắt tay RTS/CTS" : " | không bắt tay")); }
        catch (Exception e) { p.Dispose(); Append(events, "Lỗi mở COM: " + e.Message); }
    }
    void CloseCom()
    {
        if (serial == null) return;
        try { serial.Dispose(); } catch { }
        serial = null; connect.Text = "Kết nối COM"; LockPcFrame(false); ctsLabel.Text = "PC CTS (<- rts_n IP): —";
    }
    // Windows chỉ đặt khung lúc mở cổng, nên khóa các ô khi COM đang mở để không hiểu nhầm là đã đổi.
    void LockPcFrame(bool locked)
    {
        foreach (var c in new Control[] { port, baud, pcBits, pcParity, pcStop, sameAsFpga, pcFlow }) c.Enabled = !locked;
        pcRts.Enabled = !(locked && pcFlow.Checked);   // đang bắt tay: driver lái RTS, ô tay vô nghĩa
    }
    // Chép khung và baud đang chọn ở khung FPGA sang bên PC, để hai đầu khớp nhanh khi demo.
    void CopyFpgaFrame()
    {
        pcBits.SelectedItem = fpgaBits.Text; pcParity.SelectedItem = fpgaParity.Text; pcStop.SelectedItem = fpgaStop.Text;
        baud.SelectedItem = fpgaBaud.Text;
        Append(events, "PC lấy theo FPGA: " + fpgaBaud.Text + " " + IpStatus.DecodeCfg(SelectedCfg()) + ". Bấm Kết nối COM để áp dụng.");
    }

    void Transmit()
    {
        if (serial == null || entry.Text.Length == 0) return;
        byte[] data = Encoding.ASCII.GetBytes(entry.Text);
        try { serial.Write(data); echo.Sent(data); sent += data.Length; foreach (byte b in data) { sentSum += b; if (sentBytes.Count < 65536) sentBytes.Add(b); } ShowStage(); Append(tx, Show(data)); entry.Clear(); }
        catch (Exception e) { Append(events, "TX lỗi: " + e.Message); }
    }
    // Đọc COM theo nhịp timer (40 ms) để không cần luồng riêng.
    void PollCom()
    {
        if (serial == null) return;
        try
        {
            var got = serial.ReadAvailable();
            if (got.Length > 0) { echo.Received(got); echoGot += got.Length; ShowStage(); Append(rx, Show(got)); }
            echoLabel.Text = "Echo: " + echo.Summary();
            // Qua mạch MAX3232 mức bị đảo: rts_n = 0 (IP còn chỗ) -> CTS asserted trên PC.
            ctsLabel.Text = "PC CTS (<- rts_n IP): " + (serial.Cts ? "asserted = IP sẵn sàng" : "off = IP đầy / rx_dis");
        }
        catch (TimeoutException) { }
        catch (Exception e) { Append(events, "COM lỗi: " + e.Message); CloseCom(); }
    }
    static string Show(byte[] d)
    {
        return string.Concat(d.Select(b => b >= 32 && b < 127 ? ((char)b).ToString() : "\\x" + b.ToString("X2")))
               + "   [" + BitConverter.ToString(d).Replace('-', ' ') + "]";
    }

    // ================= Kênh trạng thái (juart-terminal) =================
    // Chạy juart-terminal ẩn, đọc stdout từng dòng. Nios in dòng "ST ..." mỗi khi trạng thái đổi.
    void ToggleJuart()
    {
        if (juart != null || statusPort != null) { StopJuart(); return; }
        if (Regex.IsMatch(juartPath.Text.Trim(), @"^COM\d+$")) { OpenStatusCom(juartPath.Text.Trim()); return; }
        if (!File.Exists(juartPath.Text)) { Append(events, "Không thấy " + juartPath.Text); return; }
        var p = new Process { StartInfo = new ProcessStartInfo(juartPath.Text)
        {
            UseShellExecute = false, CreateNoWindow = true,
            RedirectStandardOutput = true, RedirectStandardInput = true, RedirectStandardError = true
        }, EnableRaisingEvents = true };
        p.OutputDataReceived += (s, e) => { if (e.Data != null) BeginInvoke((Action)(() => OnNiosLine(e.Data))); };
        p.ErrorDataReceived += (s, e) => { if (e.Data != null) BeginInvoke((Action)(() => Append(events, "juart: " + e.Data))); };
        p.Exited += (s, e) => BeginInvoke((Action)(() => { Append(events, "juart-terminal đã thoát"); juart = null; jtag.Text = "Kết nối CPU"; }));
        try { p.Start(); p.BeginOutputReadLine(); p.BeginErrorReadLine(); juart = p; jtag.Text = "Ngắt CPU"; SendNios(IpStatus.DumpCommand); }
        catch (Exception e) { Append(events, "Không chạy được juart-terminal: " + e.Message); }
    }
    void StopJuart()
    {
        if (statusPort != null) { try { statusPort.Dispose(); } catch { } statusPort = null; jtag.Text = "Kết nối CPU"; }
        if (juart == null) return;
        try { if (!juart.HasExited) juart.Kill(); } catch { }
        juart = null; jtag.Text = "Kết nối CPU";
    }
    // USB CDC bỏ qua baud. DataReceived chạy trên luồng phụ: gom byte vào statusBuf, tách theo \n rồi BeginInvoke như handler juart.
    void OpenStatusCom(string name)
    {
        var p = new SerialPort(name, 115200) { NewLine = "\n", WriteTimeout = 1000 };
        p.DataReceived += (s, e) =>
        {
            string chunk;
            try { chunk = p.ReadExisting(); } catch { return; }
            var lines = new System.Collections.Generic.List<string>();
            lock (p)
            {
                statusBuf += chunk; int i;
                while ((i = statusBuf.IndexOf('\n')) >= 0) { lines.Add(statusBuf.Substring(0, i).TrimEnd('\r')); statusBuf = statusBuf.Substring(i + 1); }
            }
            foreach (var l in lines) { var line = l; BeginInvoke((Action)(() => OnNiosLine(line))); }
        };
        try { p.Open(); statusBuf = ""; statusPort = p; jtag.Text = "Ngắt CPU"; SendNios(IpStatus.DumpCommand); }
        catch (Exception e) { p.Dispose(); Append(events, "Lỗi mở COM trạng thái " + name + ": " + e.Message); }
    }
    // Giá trị sẽ ghi, tính từ các ô chọn. Hiện trước để người xem thấy CFG/BAUD hex trước khi bấm ghi.
    int SelectedCfg()  { return IpStatus.BuildCfg(int.Parse(fpgaBits.Text), fpgaParity.Text[0], int.Parse(fpgaStop.Text)); }
    // Ô tự nhập có chữ thì dùng nó (null + error nếu sai), trống thì dùng cột chuẩn.
    int? SelectedBaud(out string error)
    {
        int? custom = IpStatus.ParseBaudInput(fpgaBaudCustom.Text, out error);
        if (custom != null || error != null) return custom;
        return IpStatus.BaudValue(int.Parse(fpgaBaud.Text));
    }
    void UpdatePreview()
    {
        string err;
        int cfg = SelectedCfg(); int? b = SelectedBaud(out err);
        if (b == null) { fpgaPreview.Text = "Ô tự nhập sai: " + err; fpgaPreview.ForeColor = Color.IndianRed; return; }
        int baud = b.Value; int? rate = IpStatus.BaudRate(baud);
        fpgaPreview.ForeColor = Color.DimGray;
        fpgaPreview.Text ="Sẽ ghi: CFG = 0x" + cfg.ToString("X2") + " (" + IpStatus.DecodeCfg(cfg) + "), BAUD = 0x" + baud.ToString("X4") +
                           " (thực tế " + (rate.HasValue ? rate + " baud, lệch " + ((rate.Value / 115200.0 - 1) * 100).ToString("+0.0;-0.0") + " % so với 115200" : "div_int = 0, IP sẽ từ chối (E5)") + ")";
    }
    // Ghi BAUD trước rồi CFG. IP từ chối khi đang phát/nhận (lỗi E4): app thấy qua b6 và ô CFG/BAUD không đổi.
    void ApplyFpgaConfig()
    {
        string err; int? baud = SelectedBaud(out err);
        if (baud == null) { Append(events, "Không ghi: ô Baud tự nhập sai (" + err + ")"); return; }
        SendNios(IpStatus.BaudCommand(baud.Value));
        SendNios(IpStatus.CfgCommand(SelectedCfg()));
        Append(events, "Nhớ chỉnh khung và baud bên PC giống vậy, nếu không byte nhận sẽ sai.");
    }

    void SendNios(string command)
    {
        if (juart == null && statusPort == null) { Append(events, "Chưa kết nối CPU, bỏ lệnh: " + command); return; }
        try
        {
            if (statusPort != null) statusPort.Write(command + "\n");
            else { juart.StandardInput.WriteLine(command); juart.StandardInput.Flush(); }
        }
        catch (Exception e) { Append(events, "Gửi lệnh lỗi: " + e.Message); return; } Append(events, "-> CPU: " + command);
    }

    void OnNiosLine(string line)
    {
        int idx, end; byte[] data;
        if (IpStatus.ParseLog(line, out idx, out data, out end))
        {
            if (data != null) { for (int i = 0; i < data.Length; i++) logGot[idx + i] = data[i]; Append(events, "CPU: " + line); return; }
            var r = IpStatus.LogCompare(sentBytes, baseRx, logGot); Append(events, r + " (CPU đã nhận tổng " + end + " byte)"); stageLabel.Text = r; return;
        }
        string error;
        var s = IpStatus.ParseStatus(line, out error);
        if (s == null) { Append(events, (error != null ? "Dòng ST hỏng (" + error + "): " : "CPU: ") + line); return; }
        lastStat = s; ShowStatus(s);
    }
    // Xoá: số PC đếm về 0, mốc = giá trị board đang báo (board không xoá bộ đếm của nó).
    void ResetStages()
    {
        sent = 0; sentSum = 0; echoGot = 0; sentBytes.Clear(); logGot.Clear();
        var c = lastStat != null && lastStat.Counters != null && lastStat.Counters.Length > 1 ? lastStat.Counters : new[] { 0, 0 };
        baseRx = c[0]; baseEcho = c[1]; baseSum = lastStat != null && lastStat.Sum.HasValue ? lastStat.Sum.Value : 0;
        ShowStage();
    }
    void ShowStage() { stageLabel.Text = IpStatus.StageText(lastStat, sent, sentSum, baseRx, baseSum, baseEcho, echoGot); }

    // Cập nhật đèn và chữ. Cờ lỗi (parity_err, frame_err, overrun) sáng đỏ, cờ thường sáng xanh.
    void ShowStatus(StatusLine s)
    {
        latchedErrors = IpStatus.LatchCounters(IpStatus.LatchErrors(latchedErrors, s.Stat), lastCounters, s.Counters);
        lastCounters = s.Counters;
        int shown = s.Stat | latchedErrors;          // đèn lỗi sáng nếu đã từng xảy ra, tới khi bấm Xoá
        for (int i = 0; i < 8; i++) SetLed(statLeds[i], (shown >> i & 1) != 0, i == 2 || i == 6 || i == 7);
        for (int i = 0; i < 4; i++) SetLed(pinLeds[i], s.Pins[i] == '1', i == 2);
        int? rate = IpStatus.BaudRate(s.Baud);
        char ch = s.Rx >= 32 && s.Rx < 127 ? (char)s.Rx : '.';
        regs.Text =
            "STAT   = 0x" + s.Stat.ToString("X2") + "  (" + IpStatus.DecodeStat(s.Stat) + ")\n" +
            "RXDATA = 0x" + s.Rx.ToString("X2") + "  '" + ch + "'\n" +
            "CFG    = 0x" + s.Cfg.ToString("X2") + "  (" + IpStatus.DecodeCfg(s.Cfg) + ")\n" +
            "BAUD   = 0x" + s.Baud.ToString("X4") + "  (" + (rate.HasValue ? rate + " baud" : "không hợp lệ") + ")\n" +
            "IER    = 0x" + s.Ier.ToString("X") + "  (" + IpStatus.DecodeIer(s.Ier) + ")\n" +
            "SPI B6 = 0x" + s.B6.ToString("X2") + "  pslverr=" + (s.Pslverr ? 1 : 0) + " cmd_err=" + (s.CmdErr ? 1 : 0) + "\n" +
            "Đếm: nhận " + s.Counters.ElementAtOrDefault(0) + " | echo " + s.Counters.ElementAtOrDefault(1) +
            " | parity " + s.Counters.ElementAtOrDefault(2) + " | frame " + s.Counters.ElementAtOrDefault(3) +
            " | overrun " + s.Counters.ElementAtOrDefault(4) + " | pslverr " + s.Counters.ElementAtOrDefault(5);
        // Hold báo từ Nios = lệnh HOLD hoặc SW2, nên có thể bật dù ô tick trên app đang tắt.
        holdLabel.Text = s.Hold ? "HOLD: ĐANG BẬT (CPU không đọc byte — gửi thêm sẽ overrun)" : "HOLD: tắt";
        holdLabel.ForeColor = s.Hold ? Color.IndianRed : Color.Black;
        if (s.Pslverr || s.CmdErr) Append(events, "Lệnh SPI bị IP từ chối: " + Brief(s));
        ShowDiag(s); ShowStage();
    }

    // tmax so với 1 ký tự ở cấu hình hiện tại: vòng lặp dài hơn thì byte kế có thể đè byte chưa đọc (overrun).
    void ShowDiag(StatusLine s)
    {
        if (s.Mis == null) { diagLabel.Text = "Chẩn đoán: — (firmware cũ không gửi mis/tmax/drop)"; diagLabel.ForeColor = Color.DimGray; return; }
        double? budget = IpStatus.CharTimeUs(s.Cfg, s.Baud);
        bool misBad = s.Mis > 0, cpuBad = budget.HasValue && s.Tmax > budget.Value, dropBad = s.Drop > 0;
        diagLabel.Text =
            "Dây  mis  = " + s.Mis + (misBad ? "   ← dây trạng thái chập chờn" : "   (tốt)") + "\n" +
            "CPU  tmax = " + s.Tmax + " µs / 1 ký tự " + (budget.HasValue ? budget.Value.ToString("0.0") : "?") + " µs" +
            (cpuBad ? "   ← CPU không kịp" : "   (kịp)") + "\n" +
            "Echo drop = " + s.Drop + (dropBad ? "   ← chuỗi quá dài, hàng đợi đầy" : "   (đủ)") +
            (s.Tslow.HasValue ? "\nVòng chậm tslow = " + s.Tslow + " µs   (chỉ chạy khi RX yên, không gây mất byte)" : "");
        // Đỏ theo overrun thật (Counters[4] > 0), không theo tmax: tmax > 1 ký tự chỉ là nguy cơ, chưa mất byte.
        bool overrun = s.Counters.ElementAtOrDefault(4) > 0;
        diagLabel.ForeColor = misBad || overrun || dropBad ? Color.IndianRed : Color.SeaGreen;
    }
    static string Brief(StatusLine s) { return "b6=0x" + s.B6.ToString("X2") + " stat=0x" + s.Stat.ToString("X2"); }

    [STAThread]
    public static void Main(string[] args)
    {
        if (args.Contains("--self-test"))
        {
            string text; bool ok = SelfTest.Run(out text);
            File.WriteAllText(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "self-test.txt"), text, Encoding.UTF8);
            Environment.ExitCode = ok ? 0 : 1; return;
        }
        Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
        Application.Run(new UartDemoApp());
    }
}
