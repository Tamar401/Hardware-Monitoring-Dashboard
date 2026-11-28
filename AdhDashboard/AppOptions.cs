namespace AdhDashboard;

/// <summary>
/// Command line: AdhDashboard [--mock] [--host 127.0.0.1] [--port 5000]
/// --mock runs with simulated data, no board or server needed.
/// </summary>
public sealed record AppOptions(bool UseMock, string Host, int Port)
{
    public static AppOptions Parse(IReadOnlyList<string> args)
    {
        var options = new AppOptions(UseMock: false, Host: "127.0.0.1", Port: 5000);

        for (int i = 0; i < args.Count; i++)
        {
            string arg = args[i].ToLowerInvariant();
            string? next = i + 1 < args.Count ? args[i + 1] : null;

            if (arg == "--mock")
            {
                options = options with { UseMock = true };
            }
            else if (arg == "--host" && next is not null)
            {
                options = options with { Host = next };
                i++;
            }
            else if (arg == "--port" && int.TryParse(next, out int port) && port is > 0 and <= 65535)
            {
                options = options with { Port = port };
                i++;
            }
        }

        return options;
    }
}
