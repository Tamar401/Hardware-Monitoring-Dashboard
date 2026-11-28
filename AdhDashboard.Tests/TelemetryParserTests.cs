using AdhDashboard.Models;
using AdhDashboard.Protocol;

namespace AdhDashboard.Tests;

public class TelemetryParserTests
{
    [Fact]
    public void ParsesFullSample()
    {
        Assert.True(TelemetryParser.TryParse("DIST:12.3,TEMP:24.5,STATE:NORMAL", out var message));
        Assert.Equal(new TelemetrySample(12.3, 24.5, AlarmState.Normal), message);
    }

    [Fact]
    public void ToleratesCarriageReturnAndSpaces()
    {
        Assert.True(TelemetryParser.TryParse(" DIST:5.0, TEMP:-3.5, STATE:cold\r", out var message));
        Assert.Equal(new TelemetrySample(5.0, -3.5, AlarmState.Cold), message);
    }

    [Fact]
    public void NaMeansMissingReading()
    {
        Assert.True(TelemetryParser.TryParse("DIST:NA,TEMP:NA,STATE:IDLE", out var message));
        Assert.Equal(new TelemetrySample(null, null, AlarmState.Idle), message);
    }

    [Fact]
    public void FieldOrderDoesNotMatter()
    {
        Assert.True(TelemetryParser.TryParse("STATE:HOT,TEMP:40.0,DIST:10.0", out var message));
        Assert.Equal(new TelemetrySample(10.0, 40.0, AlarmState.Hot), message);
    }

    [Theory]
    [InlineData(null)]
    [InlineData("")]
    [InlineData("   ")]
    [InlineData("garbage")]
    [InlineData("ST:12.3,TEMP:24.5,STATE:NORMAL")]     // partial first line after reconnect
    [InlineData("DIST:12.3,TEMP:24.5")]                // missing state
    [InlineData("DIST:abc,TEMP:24.5,STATE:NORMAL")]    // bad number
    [InlineData("DIST:12.3,TEMP:24.5,STATE:PANIC")]    // unknown state
    [InlineData("DIST:12,3,TEMP:24.5,STATE:NORMAL")]   // comma decimal separator
    [InlineData("DIST:NaN,TEMP:24.5,STATE:NORMAL")]
    [InlineData("EVT:")]
    [InlineData("EVT:STATE:PANIC")]
    public void RejectsMalformedLinesWithoutThrowing(string? line)
    {
        Assert.False(TelemetryParser.TryParse(line, out var message));
        Assert.Null(message);
    }

    [Fact]
    public void ParsesBootEvent()
    {
        Assert.True(TelemetryParser.TryParse("EVT:BOOT", out var message));
        Assert.Equal(new DeviceEvent("BOOT"), message);
    }

    [Fact]
    public void ParsesStateChangeEvent()
    {
        Assert.True(TelemetryParser.TryParse("EVT:STATE:HOT", out var message));
        Assert.Equal(new DeviceEvent("STATE", AlarmState.Hot), message);
    }
}
