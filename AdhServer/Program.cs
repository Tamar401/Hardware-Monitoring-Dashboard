using AdhServer;

// AdhServer: bridges the STM32's serial telemetry (USB virtual COM port) to TCP clients.
//
//   STM32 --UART/USB--> SerialLineReader --> TcpTelemetryServer --TCP--> Dashboard(s)
//
// Usage: AdhServer [--serial COM3] [--baud 115200] [--port 5000]

ServerOptions options;
try
{
    options = ServerOptions.Parse(args);
}
catch (ArgumentException ex)
{
    Console.Error.WriteLine(ex.Message);
    Console.Error.WriteLine(ServerOptions.Usage);
    return 1;
}

using var cts = new CancellationTokenSource();
Console.CancelKeyPress += (_, e) =>
{
    e.Cancel = true;      // let the app shut down gracefully
    cts.Cancel();
};

var tcpServer = new TcpTelemetryServer(options.TcpPort);
var serialReader = new SerialLineReader(options.SerialPort, options.BaudRate, tcpServer.Publish);

Log.Info($"AdhServer starting (serial {options.SerialPort} @ {options.BaudRate}, TCP port {options.TcpPort}). Ctrl+C to stop.");

await Task.WhenAll(serialReader.RunAsync(cts.Token), tcpServer.RunAsync(cts.Token));

Log.Info("AdhServer stopped.");
return 0;
