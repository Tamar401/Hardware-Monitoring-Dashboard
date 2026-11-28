using System.Collections.Concurrent;
using System.Net;
using System.Net.Sockets;
using System.Text;
using System.Threading.Channels;

namespace AdhServer;

/// <summary>
/// Accepts any number of TCP clients and broadcasts every published line to all of them.
/// Each client has its own bounded queue, so one slow client never blocks the serial
/// reader or the other clients - it just drops its oldest lines.
/// </summary>
public sealed class TcpTelemetryServer(int port)
{
    private const int ClientQueueCapacity = 100;

    private readonly ConcurrentDictionary<int, Channel<string>> _clients = new();
    private int _nextClientId;

    public void Publish(string line)
    {
        foreach (var queue in _clients.Values)
        {
            queue.Writer.TryWrite(line);   // DropOldest: never blocks, never fails
        }
    }

    public async Task RunAsync(CancellationToken ct)
    {
        var listener = new TcpListener(IPAddress.Any, port);
        listener.Start();
        Log.Info($"Listening for dashboards on TCP port {port}.");

        try
        {
            while (!ct.IsCancellationRequested)
            {
                TcpClient client = await listener.AcceptTcpClientAsync(ct);
                _ = HandleClientAsync(client, ct);   // all exceptions are handled inside
            }
        }
        catch (OperationCanceledException) when (ct.IsCancellationRequested)
        {
        }
        finally
        {
            listener.Stop();
        }
    }

    private async Task HandleClientAsync(TcpClient client, CancellationToken serverToken)
    {
        int id = Interlocked.Increment(ref _nextClientId);
        EndPoint? endpoint = client.Client.RemoteEndPoint;
        var queue = Channel.CreateBounded<string>(new BoundedChannelOptions(ClientQueueCapacity)
        {
            FullMode = BoundedChannelFullMode.DropOldest,
            SingleReader = true,
        });

        using var clientCts = CancellationTokenSource.CreateLinkedTokenSource(serverToken);
        _clients[id] = queue;
        Log.Info($"Dashboard connected: {endpoint} ({_clients.Count} connected).");

        try
        {
            using (client)
            {
                NetworkStream stream = client.GetStream();
                _ = CancelWhenClientClosesAsync(stream, clientCts);

                await foreach (string line in queue.Reader.ReadAllAsync(clientCts.Token))
                {
                    byte[] bytes = Encoding.ASCII.GetBytes(line + "\n");
                    await stream.WriteAsync(bytes, clientCts.Token);
                }
            }
        }
        catch (Exception ex) when (ex is OperationCanceledException or IOException or SocketException or ObjectDisposedException)
        {
        }
        finally
        {
            _clients.TryRemove(id, out _);
            Log.Info($"Dashboard disconnected: {endpoint} ({_clients.Count} connected).");
        }
    }

    // Detects a client that closed the connection even while there is nothing to send.
    private static async Task CancelWhenClientClosesAsync(NetworkStream stream, CancellationTokenSource clientCts)
    {
        byte[] buffer = new byte[64];
        try
        {
            while (await stream.ReadAsync(buffer, clientCts.Token) > 0)
            {
                // clients don't send anything meaningful - ignore
            }
        }
        catch
        {
            // any read error means the connection is gone
        }

        try
        {
            clientCts.Cancel();
        }
        catch (ObjectDisposedException)
        {
            // the client handler already finished
        }
    }
}
