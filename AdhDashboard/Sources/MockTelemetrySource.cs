using System.Globalization;
using System.Runtime.CompilerServices;

namespace AdhDashboard.Sources;

/// <summary>
/// Simulates the board for UI development without hardware. Produces exactly the same
/// protocol as the firmware: an object slowly approaches and leaves while the temperature
/// drifts between cold and hot, so every alarm state is exercised.
/// </summary>
public sealed class MockTelemetrySource : ITelemetrySource
{
    private static readonly TimeSpan SamplePeriod = TimeSpan.FromMilliseconds(100);

    // Same thresholds as projectCL/Core/Inc/app_config.h
    private const double TriggerCm = 20, HotC = 35, ColdC = 10;

    public string Description => "Simulator";

    public event Action<ConnectionStatus, string?>? StatusChanged;

    public async IAsyncEnumerable<string> ReadLinesAsync([EnumeratorCancellation] CancellationToken ct)
    {
        StatusChanged?.Invoke(ConnectionStatus.Connected, null);
        var random = new Random();
        string previousState = "IDLE";
        double t = 0;

        yield return "EVT:BOOT";

        while (!ct.IsCancellationRequested)
        {
            await Task.Delay(SamplePeriod, ct);
            t += SamplePeriod.TotalSeconds;

            double distance = 80 + 75 * Math.Sin(t * 2 * Math.PI / 20) + random.NextDouble() * 4 - 2;   // 20 s cycle
            double temperature = 22 + 18 * Math.Sin(t * 2 * Math.PI / 45) + random.NextDouble() - 0.5;  // 45 s cycle
            bool noEcho = random.NextDouble() < 0.02;

            string state = noEcho || distance >= TriggerCm ? "IDLE"
                         : temperature > HotC ? "HOT"
                         : temperature < ColdC ? "COLD"
                         : "NORMAL";

            if (state != previousState)
            {
                previousState = state;
                yield return $"EVT:STATE:{state}";
            }

            string dist = noEcho ? "NA" : distance.ToString("F1", CultureInfo.InvariantCulture);
            string temp = temperature.ToString("F1", CultureInfo.InvariantCulture);
            yield return $"DIST:{dist},TEMP:{temp},STATE:{state}";
        }
    }
}
