using AdhDashboard.Protocol;
using AdhDashboard.Sources;

namespace AdhDashboard.Tests;

public class MockTelemetrySourceTests
{
    [Fact]
    public async Task EmitsOnlyLinesTheParserAccepts()
    {
        var source = new MockTelemetrySource();
        using var cts = new CancellationTokenSource();
        int count = 0;

        await foreach (string line in source.ReadLinesAsync(cts.Token))
        {
            Assert.True(TelemetryParser.TryParse(line, out _), $"Unparseable line: {line}");
            if (++count == 10)
            {
                break;
            }
        }

        Assert.Equal(10, count);
    }
}
