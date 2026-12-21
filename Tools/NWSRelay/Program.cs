using System.Diagnostics;
using System.Net;
using System.Net.Security;
using System.Net.Sockets;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace NWSRelay;

/// <summary>
/// Internet play for NWS without VPN / port forwarding / accounts.
///
/// Public MQTT brokers are used only for a tiny rendezvous exchange (room code, public
/// UDP endpoints). Game packets then travel directly between the two helpers over UDP
/// after a standard NAT hole-punch. The host helper forwards UDP to the Unreal listen
/// server on 127.0.0.1:7777; the guest helper exposes a local UDP port to the client.
/// </summary>
internal static class Program
{
    private static string _mode = "";
    private static string _infoPath = "";
    private static string _stopPath = "";
    private static string _logPath = "";
    private static int _parentPid = 0;
    private static readonly object InfoLock = new();
    private static readonly UTF8Encoding Utf8NoBom = new(false);
    private static readonly (string Code, string Host, int Port)[] Brokers =
    {
        ("E", "broker.emqx.io", 8883),
        ("H", "broker.hivemq.com", 8883)
    };
    private static readonly (string Host, int Port)[] StunServers =
    {
        ("stun.cloudflare.com", 3478),
        ("stun.sipgate.net", 3478),
        ("stun.syncthing.net", 3478)
    };

    private static int Main(string[] args)
    {
        if (args.Length == 0)
        {
            Console.Error.WriteLine("NWSRelay host --game-port <port> --info <file> --parent-pid <pid>");
            Console.Error.WriteLine("NWSRelay connect --invite <NWS3-X-ROOM> --info <file> --parent-pid <pid>");
            return 64;
        }
        _mode = args[0].ToLowerInvariant();
        for (int i = 1; i < args.Length; i++)
        {
            if (args[i] == "--info" && i + 1 < args.Length) { _infoPath = args[++i]; }
            else if (args[i] == "--stop" && i + 1 < args.Length) { _stopPath = args[++i]; }
            else if (args[i] == "--parent-pid" && i + 1 < args.Length) { int.TryParse(args[++i], out _parentPid); }
        }
        if (string.IsNullOrWhiteSpace(_infoPath)) { _infoPath = Path.Combine(Path.GetTempPath(), "NWSRelay", "relay.json"); }
        if (string.IsNullOrWhiteSpace(_stopPath)) { _stopPath = _infoPath + ".stop"; }
        _logPath = Path.ChangeExtension(_infoPath, ".log");
        Directory.CreateDirectory(Path.GetDirectoryName(_infoPath)!);
        try { File.WriteAllText(_logPath, ""); } catch { }
        Log($"start mode={_mode} pid={Environment.ProcessId} parent={_parentPid}");
        try
        {
            return (_mode == "host" ? RunHost(args).GetAwaiter().GetResult()
                : _mode == "connect" ? RunConnect(args).GetAwaiter().GetResult()
                : 64);
        }
        catch (Exception ex)
        {
            Log("fatal " + ex);
            WriteInfo("failed", "Ошибка интернет-моста: " + ex.Message);
            return 1;
        }
    }

    private static string ArgValue(string[] args, string name, string fallback = "")
    {
        for (int i = 1; i + 1 < args.Length; i++) { if (args[i] == name) { return args[i + 1]; } }
        return fallback;
    }

    private static string RandomHex(int bytes) => Convert.ToHexString(RandomNumberGenerator.GetBytes(bytes)).ToLowerInvariant();

    internal static void Log(string message)
    {
        try { File.AppendAllText(_logPath, $"{DateTime.Now:HH:mm:ss.fff} {message}\n", Utf8NoBom); } catch { }
    }

    private static void WriteInfo(string status, string detail, string invite = "", int localPort = 0)
    {
        lock (InfoLock)
        {
            try
            {
                string json = JsonSerializer.Serialize(new { mode = _mode, status, invite, localPort, detail, pid = Environment.ProcessId }, new JsonSerializerOptions { Encoder = System.Text.Encodings.Web.JavaScriptEncoder.UnsafeRelaxedJsonEscaping });
                string tmp = _infoPath + ".tmp";
                File.WriteAllText(tmp, json, Utf8NoBom);
                File.Move(tmp, _infoPath, true);
            }
            catch (Exception ex) { Log("write info failed: " + ex.Message); }
        }
    }

    private static bool ParentGone()
    {
        if (_parentPid <= 0) { return false; }
        try { using var p = Process.GetProcessById(_parentPid); return p.HasExited; }
        catch { return true; }
    }

    private static CancellationToken StartWatchdog(CancellationTokenSource cts)
    {
        var thread = new Thread(() =>
        {
            while (!cts.IsCancellationRequested)
            {
                if (File.Exists(_stopPath) || ParentGone()) { Log("watchdog requested stop"); cts.Cancel(); return; }
                Thread.Sleep(250);
            }
        }) { IsBackground = true, Name = "NWSRelayWatchdog" };
        thread.Start();
        return cts.Token;
    }

    private static async Task DelayQuiet(int ms, CancellationToken ct)
    {
        try { await Task.Delay(ms, ct); } catch (OperationCanceledException) { }
    }

    private static string TopicFor(string room, string side, string clientId = "")
        => string.IsNullOrEmpty(clientId) ? $"nwsgame/{room}/{side}" : $"nwsgame/{room}/{side}/{clientId}";

    private static string InviteCode(string brokerCode, string room) => $"NWS3-{brokerCode}-{room}";

    private static bool ParseInvite(string raw, out int brokerIndex, out string room)
    {
        brokerIndex = -1; room = "";
        string s = (raw ?? "").Trim().ToLowerInvariant();
        if (s.Contains("://", StringComparison.Ordinal)) { s = s[(s.IndexOf("://", StringComparison.Ordinal) + 3)..]; }
        s = s.Replace(" ", "").Replace("-", "").Replace("_", "");
        if (s.StartsWith("nws3", StringComparison.Ordinal)) { s = s[4..]; }
        if (s.Length < 17) { return false; }
        char c = char.ToUpperInvariant(s[0]);
        for (int i = 0; i < Brokers.Length; i++) { if (Brokers[i].Code[0] == c) { brokerIndex = i; break; } }
        if (brokerIndex < 0) { return false; }
        string r = s[1..];
        if (r.Length != 16 || !r.All(Uri.IsHexDigit)) { return false; }
        room = r.ToLowerInvariant();
        return true;
    }

    private static byte[] ProbePacket(string room) => Encoding.ASCII.GetBytes("NWS3-PROBE-" + room);
    private static byte[] AckPacket(string room) => Encoding.ASCII.GetBytes("NWS3-ACK-" + room);
    private static readonly Encoding ASCII = Encoding.ASCII;
    private static bool IsControl(byte[] data, string room)
    {
        if (data.Length < 11) { return false; }
        return data.AsSpan().SequenceEqual(ProbePacket(room)) || data.AsSpan().SequenceEqual(AckPacket(room));
    }

    private sealed class HoleState
    {
        public IPEndPoint? Peer;
        public volatile bool Ready;
        public readonly object Lock = new();
        public void SetPeer(IPEndPoint endpoint)
        {
            lock (Lock) { Peer = endpoint; Ready = true; }
        }
        public IPEndPoint? GetPeer() { lock (Lock) { return Peer; } }
    }

    // ------------------------------------------------------------------------------------
    // host
    // ------------------------------------------------------------------------------------
    private static async Task<int> RunHost(string[] args)
    {
        int gamePort = int.TryParse(ArgValue(args, "--game-port", "7777"), out int gp) ? gp : 7777;
        var cts = new CancellationTokenSource();
        CancellationToken ct = StartWatchdog(cts);
        MqttConnection? readMqtt = null, writeMqtt = null;
        UdpClient? hole = null, gameUdp = null;
        try
        {
            string room = RandomHex(8);
            WriteInfo("starting", "Ищу внешний адрес и готовлю NAT-туннель...");
            hole = new UdpClient(new IPEndPoint(IPAddress.Any, 0));
            IPEndPoint? mapped = await StunClient.DiscoverAsync(hole, StunServers, ct);
            if (mapped == null)
            {
                WriteInfo("failed", "STUN не ответил. Интернет-подключение невозможно, локальная сеть работает.");
                return 4;
            }
            Log($"HOST mapped udp {mapped}; local={hole.Client.LocalEndPoint}");
            var peerState = new HoleState();
            byte[] probe = ProbePacket(room), ack = AckPacket(room);
            int chosenBroker = -1;
            for (int b = 0; b < Brokers.Length && readMqtt == null && !ct.IsCancellationRequested; b++)
            {
                try
                {
                    string cid = "nws3-host-" + RandomHex(4);
                    var r = await MqttConnection.ConnectAsync(Brokers[b].Host, Brokers[b].Port, cid + "-r", ct);
                    await r.SubscribeAsync(TopicFor(room, "h") + "/+", 1, ct);
                    var w = await MqttConnection.ConnectAsync(Brokers[b].Host, Brokers[b].Port, cid + "-w", ct);
                    w.StartKeepaliveOnly();
                    readMqtt = r; writeMqtt = w; chosenBroker = b;
                    string invite = InviteCode(Brokers[b].Code, room);
                    Log($"HOST READY broker={Brokers[b].Host} invite={invite} mapped={mapped}");
                    WriteInfo("ready", "Интернет-приглашение готово. Отправьте код другу.", invite);
                    readMqtt.MessageReceived = (topic, payload) =>
                    {
                        string prefix = TopicFor(room, "h") + "/";
                        if (!topic.StartsWith(prefix, StringComparison.Ordinal)) { return; }
                        string clientId = topic[prefix.Length..];
                        string text = ASCII.GetString(payload);
                        string helloPrefix = $"NWSHELLO:{room}:";
                        if (!text.StartsWith(helloPrefix, StringComparison.Ordinal)) { return; }
                        if (!TryParseEndpoint(text[helloPrefix.Length..], out var clientEndpoint)) { return; }
                        Log($"signals: hello from {clientEndpoint} (client '{clientId}')");
                        _ = Task.Run(async () =>
                        {
                            try
                            {
                                string answer = $"NWSANSWER:{room}:{mapped.Address}:{mapped.Port}";
                                await writeMqtt.PublishAsync(TopicFor(room, "c", clientId), ASCII.GetBytes(answer), ct);
                            }
                            catch (Exception ex) { Log("send answer error " + ex.Message); }
                        });
                        _ = Task.Run(async () =>
                        {
                            // Send first, both to open our firewall state and to reach cone NATs.
                            while (!ct.IsCancellationRequested && !peerState.Ready)
                            {
                                try { hole.Send(probe, probe.Length, clientEndpoint); } catch { }
                                await DelayQuiet(450, ct);
                            }
                        });
                    };
                    readMqtt.StartReceiveLoop();
                    break;
                }
                catch (Exception ex)
                {
                    Log($"broker {Brokers[b].Host} failed: {ex.Message}");
                    try { readMqtt?.Dispose(); writeMqtt?.Dispose(); } catch { }
                    readMqtt = null; writeMqtt = null;
                }
            }
            if (readMqtt == null || writeMqtt == null)
            {
                WriteInfo("failed", "Сигнальный сервер недоступен. Попробуйте ещё раз или используйте локальную сеть.");
                return 5;
            }

            gameUdp = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
            gameUdp.Connect(new IPEndPoint(IPAddress.Loopback, gamePort));
            _ = Task.Run(async () =>
            {
                try
                {
                    while (!ct.IsCancellationRequested)
                    {
                        var r = await gameUdp.ReceiveAsync(ct);
                        var p = peerState.GetPeer();
                        if (p != null && r.Buffer.Length > 0)
                        {
                            try { hole.Send(r.Buffer, r.Buffer.Length, p); } catch { }
                        }
                    }
                }
                catch { }
            });
            // Public MQTT signaling is not needed for game data; the UDP sockets below carry it.
            _ = Task.Run(async () =>
            {
                try
                {
                    while (!ct.IsCancellationRequested)
                    {
                        UdpReceiveResult r = await hole.ReceiveAsync(ct);
                        byte[] data = r.Buffer;
                        if (IsControl(data, room))
                        {
                            Log($"udp control from {r.RemoteEndPoint} len={data.Length} ready={peerState.Ready}");
                            if (data.Length == probe.Length && data.AsSpan().SequenceEqual(probe))
                            {
                                peerState.SetPeer(r.RemoteEndPoint);
                                try { hole.Send(ack, ack.Length, r.RemoteEndPoint); } catch { }
                            }
                            continue;
                        }
                        var cur = peerState.GetPeer();
                        if (cur == null || !cur.Equals(r.RemoteEndPoint)) { continue; }
                        try { gameUdp.Send(data, data.Length); } catch { }
                    }
                }
                catch (OperationCanceledException) { }
                catch (Exception ex) { Log("host hole loop: " + ex.Message); }
            });
            _ = Task.Run(async () =>
            {
                // Refresh the NAT mapping while waiting for a friend.
                try
                {
                    while (!ct.IsCancellationRequested)
                    {
                        await Task.Delay(18000, ct);
                        var req = StunClient.CreateBindingRequest();
                        foreach (var s in StunServers)
                        {
                            var ip = await Resolve(s.Host, ct);
                            if (ip != null) { try { hole.Send(req, req.Length, new IPEndPoint(ip, s.Port)); } catch { } break; }
                        }
                    }
                }
                catch { }
            });

            while (!ct.IsCancellationRequested && readMqtt.IsConnected && writeMqtt.IsConnected) { await DelayQuiet(400, ct); }
            if (!ct.IsCancellationRequested) { WriteInfo("failed", "Сигнальный сервер разорвал соединение. Перезапустите лобби."); }
        }
        catch (OperationCanceledException) { }
        catch (Exception ex)
        {
            Log("host error " + ex);
            if (!ct.IsCancellationRequested) { WriteInfo("failed", "Ошибка интернет-туннеля: " + ex.Message); }
        }
        finally
        {
            try { hole?.Dispose(); } catch { }
            try { gameUdp?.Dispose(); } catch { }
            readMqtt?.Dispose(); writeMqtt?.Dispose();
            Log("host exit");
        }
        return 0;
    }

    // ------------------------------------------------------------------------------------
    // connect
    // ------------------------------------------------------------------------------------
    private static async Task<int> RunConnect(string[] args)
    {
        string invite = ArgValue(args, "--invite");
        if (!ParseInvite(invite, out int brokerIndex, out string room))
        {
            WriteInfo("failed", "Код приглашения не распознан. Нужен код вида NWS3-E-0123456789ABCDEF.");
            return 65;
        }
        var broker = Brokers[brokerIndex];
        string clientId = RandomHex(4);
        var cts = new CancellationTokenSource();
        CancellationToken ct = StartWatchdog(cts);
        WriteInfo("starting", "Связываюсь с хостом через интернет...");
        MqttConnection? readMqtt = null, writeMqtt = null;
        UdpClient? hole = null, gameUdp = null;
        try
        {
            readMqtt = await MqttConnection.ConnectAsync(broker.Host, broker.Port, "nws3-guest-" + clientId + "-r", ct);
            string answerTopic = TopicFor(room, "c", clientId);
            await readMqtt.SubscribeAsync(answerTopic, 1, ct);
            writeMqtt = await MqttConnection.ConnectAsync(broker.Host, broker.Port, "nws3-guest-" + clientId + "-w", ct);
            writeMqtt.StartKeepaliveOnly();

            hole = new UdpClient(new IPEndPoint(IPAddress.Any, 0));
            IPEndPoint? myMapped = await StunClient.DiscoverAsync(hole, StunServers, ct);
            if (myMapped == null)
            {
                WriteInfo("failed", "STUN не ответил. Не удалось определить внешний адрес.");
                return 4;
            }
            Log($"GUEST mapped udp {myMapped}; local={hole.Client.LocalEndPoint}");
            var hostEndpointTcs = new TaskCompletionSource<IPEndPoint>(TaskCreationOptions.RunContinuationsAsynchronously);
            readMqtt.MessageReceived = (topic, payload) =>
            {
                if (topic != answerTopic) { return; }
                string text = ASCII.GetString(payload);
                string prefix = $"NWSANSWER:{room}:";
                if (!text.StartsWith(prefix, StringComparison.Ordinal)) { return; }
                if (TryParseEndpoint(text[prefix.Length..], out var endpoint))
                {
                    Log("signals: answer host endpoint " + endpoint);
                    hostEndpointTcs.TrySetResult(endpoint);
                }
            };
            readMqtt.StartReceiveLoop();

            byte[] probe = ProbePacket(room), ack = AckPacket(room);
            var peerState = new HoleState();
            var uePeerHolder = new IPEndPoint?[1];
            gameUdp = new UdpClient(new IPEndPoint(IPAddress.Loopback, 0));
            int localPort = ((IPEndPoint)gameUdp.Client.LocalEndPoint!).Port;

            object ueLock = new();
            var readySignal = new TaskCompletionSource<bool>(TaskCreationOptions.RunContinuationsAsynchronously);
            _ = Task.Run(async () =>
            {
                try
                {
                    while (!ct.IsCancellationRequested)
                    {
                        UdpReceiveResult r = await hole.ReceiveAsync(ct);
                        byte[] data = r.Buffer;
                        if (IsControl(data, room))
                        {
                            Log($"udp control from {r.RemoteEndPoint} len={data.Length} ready={peerState.Ready}");
                            if (data.Length == probe.Length && data.AsSpan().SequenceEqual(probe))
                            {
                                peerState.SetPeer(r.RemoteEndPoint);
                                readySignal.TrySetResult(true);
                                try { hole.Send(ack, ack.Length, r.RemoteEndPoint); } catch { }
                            }
                            else if (data.Length == ack.Length && data.AsSpan().SequenceEqual(ack))
                            {
                                peerState.SetPeer(r.RemoteEndPoint);
                                readySignal.TrySetResult(true);
                            }
                            continue;
                        }
                        if (!peerState.Ready) { continue; }
                        var cur = peerState.GetPeer();
                        if (cur == null || !cur.Equals(r.RemoteEndPoint)) { continue; }
                        IPEndPoint? ue;
                        lock (ueLock) { ue = uePeerHolder[0]; }
                        if (ue != null && data.Length > 0) { try { gameUdp.Send(data, data.Length, ue); } catch { } }
                    }
                }
                catch (OperationCanceledException) { }
                catch (Exception ex) { Log("guest hole loop: " + ex.Message); }
            });
            _ = Task.Run(async () =>
            {
                try
                {
                    while (!ct.IsCancellationRequested)
                    {
                        UdpReceiveResult r = await gameUdp.ReceiveAsync(ct);
                        lock (ueLock) { uePeerHolder[0] = r.RemoteEndPoint; }
                        var p = peerState.GetPeer();
                        if (p != null && r.Buffer.Length > 0) { try { hole.Send(r.Buffer, r.Buffer.Length, p); } catch { } }
                    }
                }
                catch (OperationCanceledException) { }
                catch (Exception ex) { Log("guest game loop: " + ex.Message); }
            });

            // Rendezvous: publish our public UDP endpoint and wait for the host's endpoint.
            string hello = $"NWSHELLO:{room}:{myMapped.Address}:{myMapped.Port}";
            byte[] helloBytes = ASCII.GetBytes(hello);
            IPEndPoint? hostEndpoint = null;
            var start = DateTime.UtcNow;
            Task? punchTask = null;
            while (!ct.IsCancellationRequested && !peerState.Ready && (DateTime.UtcNow - start).TotalSeconds < 28)
            {
                if (hostEndpointTcs.Task.IsCompletedSuccessfully) { hostEndpoint = hostEndpointTcs.Task.Result; break; }
                try { await writeMqtt.PublishAsync(TopicFor(room, "h", clientId), helloBytes, ct); } catch (Exception ex) { Log("hello publish: " + ex.Message); break; }
                var done = await Task.WhenAny(hostEndpointTcs.Task, Task.Delay(1800, ct));
                if (hostEndpointTcs.Task.IsCompletedSuccessfully) { hostEndpoint = hostEndpointTcs.Task.Result; break; }
            }
            if (hostEndpoint == null)
            {
                WriteInfo("failed", "Хост не ответил. Проверьте код приглашения или пересоздайте лобби.");
                return 6;
            }
            Log("punching to host " + hostEndpoint);
            punchTask = Task.Run(async () =>
            {
                while (!ct.IsCancellationRequested && !peerState.Ready)
                {
                    try { hole.Send(probe, probe.Length, hostEndpoint); } catch { }
                    await DelayQuiet(400, ct);
                }
            });
            var winner = await Task.WhenAny(readySignal.Task, Task.Delay(20000, ct));
            if (winner != readySignal.Task)
            {
                WriteInfo("failed", "Не удалось пробить NAT. Включите VPN (Radmin/ZeroTier) или проверьте сеть.");
                return 7;
            }
            Log($"CONNECT READY localPort={localPort} peer={peerState.GetPeer()}");
            WriteInfo("ready", "Прямое интернет-соединение установлено. Подключаем игру...", invite, localPort);
            // Keep the game bridge alive until stopped or the peer/MQTT dies.
            var monitor = Task.Run(async () =>
            {
                while (!ct.IsCancellationRequested && readMqtt.IsConnected && writeMqtt.IsConnected) { await DelayQuiet(500, ct); }
                return;
            });
            await Task.WhenAny(monitor, Task.Delay(Timeout.Infinite, ct));
            if (!ct.IsCancellationRequested) { WriteInfo("failed", "Соединение с хостом потеряно."); }
        }
        catch (OperationCanceledException) { }
        catch (Exception ex)
        {
            Log("connect error " + ex);
            if (!ct.IsCancellationRequested) { WriteInfo("failed", "Не удалось подключиться к лобби: " + ex.Message); }
        }
        finally
        {
            try { hole?.Dispose(); } catch { }
            try { gameUdp?.Dispose(); } catch { }
            readMqtt?.Dispose(); writeMqtt?.Dispose();
            Log("client exit");
        }
        return 0;
    }

    private static bool TryParseEndpoint(string text, out IPEndPoint endpoint)
    {
        endpoint = new IPEndPoint(IPAddress.None, 0);
        int colon = text.LastIndexOf(':');
        if (colon <= 0) { return false; }
        if (!IPAddress.TryParse(text[..colon], out var ip)) { return false; }
        if (!int.TryParse(text[(colon + 1)..], out int port) || port < 1 || port > 65535) { return false; }
        endpoint = new IPEndPoint(ip, port);
        return true;
    }

    private static async Task<IPAddress?> Resolve(string host, CancellationToken ct)
    {
        try
        {
            var addrs = await Dns.GetHostAddressesAsync(host, ct);
            return addrs.FirstOrDefault(a => a.AddressFamily == AddressFamily.InterNetwork);
        }
        catch { return null; }
    }
}

/// <summary>Minimal STUN Binding request (RFC 5389) for IPv4 UDP.</summary>
internal static class StunClient
{
    private const uint Magic = 0x2112A442;
    public static byte[] CreateBindingRequest()
    {
        byte[] b = new byte[20];
        b[0] = 0; b[1] = 1; // Binding request
        b[4] = 0x21; b[5] = 0x12; b[6] = 0xA4; b[7] = 0x42;
        RandomNumberGenerator.Fill(b.AsSpan(8, 12));
        return b;
    }

    public static async Task<IPEndPoint?> DiscoverAsync(UdpClient socket, (string Host, int Port)[] servers, CancellationToken outer)
    {
        foreach (var s in servers)
        {
            try
            {
                using var timeout = CancellationTokenSource.CreateLinkedTokenSource(outer);
                timeout.CancelAfter(TimeSpan.FromSeconds(3));
                var addrs = await Dns.GetHostAddressesAsync(s.Host, timeout.Token);
                var serverIp = addrs.FirstOrDefault(a => a.AddressFamily == AddressFamily.InterNetwork);
                if (serverIp == null) { continue; }
                var server = new IPEndPoint(serverIp, s.Port);
                for (int attempt = 0; attempt < 2; attempt++)
                {
                    byte[] req = CreateBindingRequest();
                    socket.Send(req, req.Length, server);
                    while (!timeout.IsCancellationRequested)
                    {
                        var r = await socket.ReceiveAsync(timeout.Token);
                        byte[] d = r.Buffer;
                        if (d.Length < 20 || d[0] != 1 || d[1] != 1) { continue; }
                        if (!d.AsSpan(8, 12).SequenceEqual(req.AsSpan(8, 12))) { continue; }
                        int i = 20;
                        while (i + 4 <= d.Length)
                        {
                            int type = (d[i] << 8) | d[i + 1];
                            int len = (d[i + 2] << 8) | d[i + 3];
                            int v = i + 4;
                            if (v + len > d.Length) { break; }
                            if (type == 0x0020 && len >= 8)
                            {
                                int port = ((d[v + 2] << 8) | d[v + 3]) ^ 0x2112;
                                byte[] ip = { (byte)(d[v + 4] ^ 0x21), (byte)(d[v + 5] ^ 0x12), (byte)(d[v + 6] ^ 0xA4), (byte)(d[v + 7] ^ 0x42) };
                                return new IPEndPoint(new IPAddress(ip), port);
                            }
                            if (type == 0x0001 && len >= 8)
                            {
                                byte[] ip = { d[v + 4], d[v + 5], d[v + 6], d[v + 7] };
                                return new IPEndPoint(new IPAddress(ip), (d[v + 2] << 8) | d[v + 3]);
                            }
                            i = v + ((len + 3) & ~3);
                        }
                    }
                }
            }
            catch (OperationCanceledException) { }
            catch (Exception ex) { Program.Log("STUN " + s.Host + ": " + ex.Message); }
        }
        return null;
    }
}

/// <summary>Small MQTT 3.1.1 over TLS client: CONNECT, SUBSCRIBE, QoS0 PUBLISH, PINGREQ.</summary>
internal sealed class MqttConnection : IDisposable
{
    private readonly TcpClient _tcp;
    private readonly SslStream _ssl;
    private readonly SemaphoreSlim _sendLock = new(1, 1);
    private readonly CancellationTokenSource _cts = new();
    private volatile bool _connected;
    private Task? _readLoop;
    private Task? _keepaliveLoop;
    public Action<string, byte[]>? MessageReceived;

    private MqttConnection(TcpClient tcp, SslStream ssl) { _tcp = tcp; _ssl = ssl; _connected = true; }
    public bool IsConnected => _connected;

    public static async Task<MqttConnection> ConnectAsync(string host, int port, string clientId, CancellationToken outer)
    {
        var tcp = new TcpClient(AddressFamily.InterNetwork) { NoDelay = true };
        using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(outer);
        timeoutCts.CancelAfter(TimeSpan.FromSeconds(9));
        CancellationToken ct = timeoutCts.Token;
        try
        {
            var addrs = await Dns.GetHostAddressesAsync(host, ct);
            var ip = addrs.FirstOrDefault(a => a.AddressFamily == AddressFamily.InterNetwork) ?? throw new Exception("нет IPv4 адреса");
            await tcp.ConnectAsync(ip, port, ct).AsTask();
            var ssl = new SslStream(tcp.GetStream(), false);
            await ssl.AuthenticateAsClientAsync(new SslClientAuthenticationOptions
            {
                TargetHost = host,
                ApplicationProtocols = new List<SslApplicationProtocol> { SslApplicationProtocol.Http11 }
            }, ct);
            var conn = new MqttConnection(tcp, ssl);
            await conn.WritePacketAsync(BuildConnect(clientId), ct);
            var ack = await conn.ReadPacketAsync(ct);
            if (ack == null || ack.Value.Type != 2 || ack.Value.Payload.Length < 2 || ack.Value.Payload[1] != 0)
            {
                throw new Exception("MQTT CONNACK: " + (ack == null ? "нет ответа" : (ack.Value.Type + "/" + ack.Value.Payload.Length)));
            }
            return conn;
        }
        catch { try { tcp.Dispose(); } catch { } throw; }
    }

    private static byte[] BuildConnect(string clientId)
    {
        using var body = new MemoryStream();
        WriteUtf8(body, "MQTT");
        body.WriteByte(4); body.WriteByte(0x02); body.WriteByte(0); body.WriteByte(60);
        WriteUtf8(body, clientId);
        return Frame(0x10, body.ToArray());
    }

    private static void WriteUtf8(Stream s, string text)
    {
        byte[] b = Encoding.UTF8.GetBytes(text);
        s.WriteByte((byte)(b.Length >> 8)); s.WriteByte((byte)b.Length);
        s.Write(b, 0, b.Length);
    }

    private static byte[] Frame(byte header, byte[] body)
    {
        using var ms = new MemoryStream(body.Length + 5);
        ms.WriteByte(header);
        int len = body.Length;
        do { byte d = (byte)(len & 0x7F); len >>= 7; if (len > 0) { d |= 0x80; } ms.WriteByte(d); } while (len > 0);
        ms.Write(body, 0, body.Length);
        return ms.ToArray();
    }

    private async Task WritePacketAsync(byte[] packet, CancellationToken ct)
    {
        await _sendLock.WaitAsync(ct);
        try { await _ssl.WriteAsync(packet, ct); await _ssl.FlushAsync(ct); }
        finally { _sendLock.Release(); }
    }

    public async Task PublishAsync(string topic, byte[] payload, CancellationToken ct)
    {
        if (!_connected) { throw new IOException("MQTT disconnected"); }
        using var body = new MemoryStream(payload.Length + topic.Length * 2 + 8);
        WriteUtf8(body, topic);
        body.Write(payload, 0, payload.Length);
        await WritePacketAsync(Frame(0x30, body.ToArray()), ct);
    }

    public async Task SubscribeAsync(string filter, int packetId, CancellationToken ct)
    {
        using var body = new MemoryStream();
        body.WriteByte((byte)(packetId >> 8)); body.WriteByte((byte)packetId);
        WriteUtf8(body, filter);
        body.WriteByte(0);
        await WritePacketAsync(Frame(0x82, body.ToArray()), ct);
        using var timeoutCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
        timeoutCts.CancelAfter(TimeSpan.FromSeconds(8));
        while (true)
        {
            var ack = await ReadPacketAsync(timeoutCts.Token);
            if (ack == null) { throw new Exception("SUBACK не получен"); }
            if (ack.Value.Type == 9)
            {
                if (ack.Value.Payload.Length >= 3 && ack.Value.Payload[^1] >= 0x80) { throw new Exception("подписка отклонена"); }
                return;
            }
        }
    }

    private async Task<bool> ReadExactAsync(byte[] buffer, int offset, int count, CancellationToken ct)
    {
        while (count > 0)
        {
            int n = await _ssl.ReadAsync(buffer.AsMemory(offset, count), ct);
            if (n <= 0) { _connected = false; return false; }
            offset += n; count -= n;
        }
        return true;
    }

    private async Task<(int Type, byte[] Payload)?> ReadPacketAsync(CancellationToken ct)
    {
        try
        {
            byte[] first = new byte[1];
            if (!await ReadExactAsync(first, 0, 1, ct)) { return null; }
            int type = first[0] >> 4;
            int multiplier = 1, remaining = 0;
            for (int i = 0; i < 4; i++)
            {
                byte[] one = new byte[1];
                if (!await ReadExactAsync(one, 0, 1, ct)) { return null; }
                remaining += (one[0] & 0x7F) * multiplier;
                if ((one[0] & 0x80) == 0) { break; }
                multiplier *= 128;
            }
            if (remaining < 0 || remaining > 1024 * 1024) { _connected = false; return null; }
            byte[] payload = new byte[remaining];
            if (!await ReadExactAsync(payload, 0, remaining, ct)) { return null; }
            return (type, payload);
        }
        catch (Exception) { _connected = false; return null; }
    }

    public void StartReceiveLoop()
    {
        if (_readLoop == null) { _readLoop = Task.Run(ReadLoopAsync); }
        if (_keepaliveLoop == null) { _keepaliveLoop = Task.Run(KeepaliveLoopAsync); }
    }
    public void StartKeepaliveOnly()
    {
        if (_keepaliveLoop == null) { _keepaliveLoop = Task.Run(KeepaliveLoopAsync); }
    }

    private async Task ReadLoopAsync()
    {
        try
        {
            while (_connected && !_cts.IsCancellationRequested)
            {
                var packet = await ReadPacketAsync(_cts.Token);
                if (packet == null) { break; }
                if (packet.Value.Type == 3 && packet.Value.Payload.Length >= 2)
                {
                    byte[] p = packet.Value.Payload;
                    int topicLen = (p[0] << 8) | p[1];
                    if (p.Length < 2 + topicLen) { continue; }
                    string topic = Encoding.UTF8.GetString(p, 2, topicLen);
                    byte[] data = p.AsSpan(2 + topicLen).ToArray();
                    try { MessageReceived?.Invoke(topic, data); } catch { }
                }
            }
        }
        catch { }
        _connected = false;
    }

    private async Task KeepaliveLoopAsync()
    {
        try
        {
            while (_connected && !_cts.IsCancellationRequested)
            {
                await Task.Delay(25000, _cts.Token);
                if (_connected) { await WritePacketAsync(new byte[] { 0xC0, 0x00 }, _cts.Token); }
            }
        }
        catch { }
    }

    public void Dispose()
    {
        _connected = false;
        try { _cts.Cancel(); } catch { }
        try { _ssl.Dispose(); } catch { }
        try { _tcp.Dispose(); } catch { }
    }
}
