namespace AdhDashboard.Sources;

public enum ConnectionStatus
{
    Connecting,
    Connected,
    Disconnected,
}

/// <summary>A stream of raw protocol lines from the device (real or simulated).</summary>
public interface ITelemetrySource
{
    /// <summary>Human readable origin, e.g. "127.0.0.1:5000" or "Simulator".</summary>
    string Description { get; }

    /// <summary>Raised from a background thread when the connection state changes.</summary>
    event Action<ConnectionStatus, string?>? StatusChanged;

    /// <summary>Yields lines until cancelled. Reconnects internally; never ends on its own.</summary>
    IAsyncEnumerable<string> ReadLinesAsync(CancellationToken ct);
}
