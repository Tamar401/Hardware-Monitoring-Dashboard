using System.IO;
using System.Net;
using System.Net.Sockets;
using AdhDashboard.Models;
using AdhDashboard.Protocol;
using AdhDashboard.Sources;
using AdhServer;

namespace AdhDashboard.Tests;

public class ServerOptionsTests
{
    [Fact]
    public void DefaultsWhenNoArguments()
    {
        Assert.Equal(new ServerOptions("COM3", 115200, 5000), ServerOptions.Parse([]));
    }

    [Fact]
    public void ParsesAllArguments()
    {
        var options = ServerOptions.Parse(["--serial", "COM7", "--baud", "9600", "--port", "6000"]);
        Assert.Equal(new ServerOptions("COM7", 9600, 6000), options);
    }

    [Theory]
    [InlineData("--port")]                 // missing value
    [InlineData("--port", "abc")]          // not a number
    [InlineData("--baud", "-5")]           // not positive
    [InlineData("--unknown", "x")]
    public void RejectsBadArguments(params string[] args)
    {
        Assert.Throws<ArgumentException>(() => ServerOptions.Parse(args));
    }
}

public class TcpTelemetryServerTests
{
    private static readonly TimeSpan Timeout = TimeSpan.FromSeconds(5);

    private static int FreePort()
    {
        var probe = new TcpListener(IPAddress.Loopback, 0);
        probe.Start();
        int port = ((IPEndPoint)probe.LocalEndpoint).Port;
        probe.Stop();
        return port;
    }

    private static async Task<StreamReader> ConnectAsync(int port, List<IDisposable> cleanup)
    {
        var client = new TcpClient();
        await client.ConnectAsync(IPAddress.Loopback, port);
        cleanup.Add(client);
        return new StreamReader(client.GetStream());
    }

    // The server registers a client asynchronously after accept - publish until the client sees data.
    private static async Task<string?> PublishUntilReceivedAsync(TcpTelemetryServer server, StreamReader reader, string line)
    {
        using var cts = new CancellationTokenSource(Timeout);
        Task<string?> read = reader.ReadLineAsync(cts.Token).AsTask();
        while (!read.IsCompleted)
        {
            server.Publish(line);
            await Task.WhenAny(read, Task.Delay(50));
        }
        return await read;
    }

    [Fact]
    public async Task BroadcastsEveryLineToAllConnectedClients()
    {
        int port = FreePort();
        var server = new TcpTelemetryServer(port);
        using var stop = new CancellationTokenSource();
        Task run = server.RunAsync(stop.Token);
        var cleanup = new List<IDisposable>();

        try
        {
            StreamReader first = await ConnectAsync(port, cleanup);
            StreamReader second = await ConnectAsync(port, cleanup);

            Assert.Equal("EVT:BOOT", await PublishUntilReceivedAsync(server, first, "EVT:BOOT"));
            Assert.Equal("EVT:BOOT", await PublishUntilReceivedAsync(server, second, "EVT:BOOT"));

            // Drain warm-up lines, then check a real sample arrives intact at both clients.
            server.Publish("MARK");
            await ReadUntilAsync(first, "MARK");
            await ReadUntilAsync(second, "MARK");

            server.Publish("DIST:15.0,TEMP:50.0,STATE:HOT");
            Assert.Equal("DIST:15.0,TEMP:50.0,STATE:HOT", await first.ReadLineAsync().WaitAsync(Timeout));
            Assert.Equal("DIST:15.0,TEMP:50.0,STATE:HOT", await second.ReadLineAsync().WaitAsync(Timeout));
        }
        finally
        {
            cleanup.ForEach(d => d.Dispose());
            stop.Cancel();
            await run.WaitAsync(Timeout);   // shuts down cleanly on cancellation
        }
    }

    [Fact]
    public async Task KeepsServingOthersAfterAClientDisconnects()
    {
        int port = FreePort();
        var server = new TcpTelemetryServer(port);
        using var stop = new CancellationTokenSource();
        Task run = server.RunAsync(stop.Token);
        var cleanup = new List<IDisposable>();

        try
        {
            var leaver = new TcpClient();
            await leaver.ConnectAsync(IPAddress.Loopback, port);
            StreamReader stayer = await ConnectAsync(port, cleanup);
            await PublishUntilReceivedAsync(server, stayer, "WARMUP");

            leaver.Dispose();   // dashboard closed
            await Task.Delay(200);

            server.Publish("MARK");
            await ReadUntilAsync(stayer, "MARK");
            server.Publish("DIST:NA,TEMP:24.0,STATE:IDLE");
            Assert.Equal("DIST:NA,TEMP:24.0,STATE:IDLE", await stayer.ReadLineAsync().WaitAsync(Timeout));
        }
        finally
        {
            cleanup.ForEach(d => d.Dispose());
            stop.Cancel();
            await run.WaitAsync(Timeout);
        }
    }

    [Fact]
    public async Task EndToEnd_ServerToDashboardSource()
    {
        int port = FreePort();
        var server = new TcpTelemetryServer(port);
        using var stop = new CancellationTokenSource(Timeout);
        Task run = server.RunAsync(stop.Token);

        var source = new NetworkTelemetrySource("127.0.0.1", port);
        var statuses = new List<ConnectionStatus>();
        source.StatusChanged += (status, _) => { lock (statuses) statuses.Add(status); };

        // Keep publishing like the serial reader would, until the dashboard source parses a sample.
        using var publishing = CancellationTokenSource.CreateLinkedTokenSource(stop.Token);
        _ = Task.Run(async () =>
        {
            while (!publishing.IsCancellationRequested)
            {
                server.Publish("DIST:12.3,TEMP:36.5,STATE:HOT");
                await Task.Delay(20);
            }
        });

        TelemetrySample? received = null;
        await foreach (string line in source.ReadLinesAsync(stop.Token))
        {
            if (TelemetryParser.TryParse(line, out var message) && message is TelemetrySample sample)
            {
                received = sample;
                break;
            }
        }

        publishing.Cancel();
        stop.Cancel();
        await run.WaitAsync(Timeout);

        Assert.Equal(new TelemetrySample(12.3, 36.5, AlarmState.Hot), received);
        lock (statuses) Assert.Contains(ConnectionStatus.Connected, statuses);
    }

    private static async Task ReadUntilAsync(StreamReader reader, string marker)
    {
        using var cts = new CancellationTokenSource(Timeout);
        while (await reader.ReadLineAsync(cts.Token) is { } line && line != marker)
        {
        }
    }
}
