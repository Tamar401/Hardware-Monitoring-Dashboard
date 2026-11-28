using System.IO;
using System.Net.Sockets;
using System.Runtime.CompilerServices;
using System.Text;
using System.Threading.Channels;

namespace AdhDashboard.Sources;

/// <summary>Reads lines from AdhServer over TCP, reconnecting automatically.</summary>
public sealed class NetworkTelemetrySource(string host, int port) : ITelemetrySource
{
    private static readonly TimeSpan ReconnectDelay = TimeSpan.FromSeconds(2);
    private const int BufferedLines = 256;

    public string Description => $"{host}:{port}";

    public event Action<ConnectionStatus, string?>? StatusChanged;

    public async IAsyncEnumerable<string> ReadLinesAsync([EnumeratorCancellation] CancellationToken ct)
    {
        // Bounded + DropOldest: if the UI ever falls behind, show fresh data instead of growing memory.
        var buffer = Channel.CreateBounded<string>(new BoundedChannelOptions(BufferedLines)
        {
            FullMode = BoundedChannelFullMode.DropOldest,
            SingleReader = true,
            SingleWriter = true,
        });

        _ = Task.Run(() => PumpAsync(buffer.Writer, ct), ct);

        await foreach (string line in buffer.Reader.ReadAllAsync(ct))
        {
            yield return line;
        }
    }

    private async Task PumpAsync(ChannelWriter<string> writer, CancellationToken ct)
    {
        try
        {
            while (!ct.IsCancellationRequested)
            {
                try
                {
                    StatusChanged?.Invoke(ConnectionStatus.Connecting, null);
                    using var client = new TcpClient();
                    await client.ConnectAsync(host, port, ct);
                    StatusChanged?.Invoke(ConnectionStatus.Connected, null);

                    using var reader = new StreamReader(client.GetStream(), Encoding.ASCII);
                    while (await reader.ReadLineAsync(ct) is { } line)
                    {
                        writer.TryWrite(line);
                    }

                    StatusChanged?.Invoke(ConnectionStatus.Disconnected, "Server closed the connection");
                }
                catch (OperationCanceledException) when (ct.IsCancellationRequested)
                {
                    break;
                }
                catch (Exception ex) when (ex is SocketException or IOException)
                {
                    StatusChanged?.Invoke(ConnectionStatus.Disconnected, ex.Message);
                }

                await Task.Delay(ReconnectDelay, ct);
            }
        }
        catch (OperationCanceledException)
        {
            // shutting down
        }
        finally
        {
            writer.TryComplete();
        }
    }
}
