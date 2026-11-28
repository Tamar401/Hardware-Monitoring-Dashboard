using System.IO.Ports;
using System.Text;

namespace AdhServer;

/// <summary>
/// Reads text lines from the serial port and hands each complete line to a callback.
/// Survives the board being unplugged / the port being busy by retrying.
/// </summary>
public sealed class SerialLineReader(string portName, int baudRate, Action<string> onLine)
{
    private static readonly TimeSpan RetryDelay = TimeSpan.FromSeconds(2);
    private static readonly TimeSpan SilenceWarning = TimeSpan.FromSeconds(5);
    private const int ReadTimeoutMs = 1000;

    // SerialPort.ReadLine is blocking, so run on a dedicated thread instead of the thread pool.
    public Task RunAsync(CancellationToken ct) =>
        Task.Factory.StartNew(() => Run(ct), ct, TaskCreationOptions.LongRunning, TaskScheduler.Default);

    private void Run(CancellationToken ct)
    {
        string? lastError = null;

        while (!ct.IsCancellationRequested)
        {
            try
            {
                ReadUntilFailure(ct, onOpened: () => lastError = null);
            }
            catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or InvalidOperationException or ArgumentException)
            {
                if (ex.Message != lastError)   // don't repeat the same warning every retry
                {
                    lastError = ex.Message;
                    Log.Warn($"Serial port {portName}: {ex.Message} Available ports: [{string.Join(", ", SerialPort.GetPortNames())}]. Retrying every {RetryDelay.TotalSeconds:0}s...");
                }
            }

            ct.WaitHandle.WaitOne(RetryDelay);
        }
    }

    private void ReadUntilFailure(CancellationToken ct, Action onOpened)
    {
        using var port = new SerialPort(portName, baudRate)
        {
            ReadTimeout = ReadTimeoutMs,
            NewLine = "\n",
            Encoding = Encoding.ASCII,
        };
        port.Open();
        port.DiscardInBuffer();   // don't forward data that piled up while nobody was reading
        Log.Info($"Serial port {portName} opened.");
        onOpened();

        bool skipPartialLine = true;   // after discarding, the first line may start mid-message
        DateTime lastData = DateTime.UtcNow;
        bool warnedSilence = false;

        while (!ct.IsCancellationRequested)
        {
            string line;
            try
            {
                line = port.ReadLine();
            }
            catch (TimeoutException)
            {
                if (!warnedSilence && DateTime.UtcNow - lastData > SilenceWarning)
                {
                    Log.Warn($"No data from the board for {SilenceWarning.TotalSeconds:0}s - is the firmware running?");
                    warnedSilence = true;
                }
                continue;
            }

            lastData = DateTime.UtcNow;
            if (warnedSilence)
            {
                Log.Info("Board data resumed.");
                warnedSilence = false;
            }

            if (skipPartialLine)
            {
                skipPartialLine = false;
                continue;
            }

            line = line.Trim();
            if (line.Length > 0)
            {
                onLine(line);
            }
        }
    }
}
