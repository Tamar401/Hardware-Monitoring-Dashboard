namespace AdhServer;

public sealed record ServerOptions(string SerialPort, int BaudRate, int TcpPort)
{
    public const string Usage = "Usage: AdhServer [--serial COM3] [--baud 115200] [--port 5000]";

    public static ServerOptions Parse(string[] args)
    {
        var options = new ServerOptions("COM3", 115200, 5000);

        for (int i = 0; i < args.Length; i++)
        {
            string value = i + 1 < args.Length ? args[i + 1] : throw new ArgumentException($"Missing value for {args[i]}.");
            options = args[i].ToLowerInvariant() switch
            {
                "--serial" => options with { SerialPort = value },
                "--baud" => options with { BaudRate = ParsePositive(value, args[i]) },
                "--port" => options with { TcpPort = ParsePositive(value, args[i]) },
                _ => throw new ArgumentException($"Unknown argument '{args[i]}'."),
            };
            i++;
        }

        return options;
    }

    private static int ParsePositive(string value, string name) =>
        int.TryParse(value, out int n) && n > 0 ? n : throw new ArgumentException($"Invalid value '{value}' for {name}.");
}
