using System.Diagnostics.CodeAnalysis;
using System.Globalization;
using AdhDashboard.Models;

namespace AdhDashboard.Protocol;

/// <summary>
/// Parses the device's line protocol (see projectCL/Core/Inc/telemetry.h):
/// <code>
///   DIST:12.3,TEMP:24.5,STATE:NORMAL     (sample; "NA" = no reading)
///   EVT:BOOT
///   EVT:STATE:HOT
/// </code>
/// Never throws: malformed lines (e.g. a partial line after reconnecting) return false.
/// </summary>
public static class TelemetryParser
{
    private const string EventPrefix = "EVT:";
    private const string StatePrefix = "STATE:";

    public static bool TryParse(string? line, [NotNullWhen(true)] out TelemetryMessage? message)
    {
        message = null;
        line = line?.Trim();
        if (string.IsNullOrEmpty(line))
        {
            return false;
        }

        return line.StartsWith(EventPrefix, StringComparison.OrdinalIgnoreCase)
            ? TryParseEvent(line[EventPrefix.Length..], out message)
            : TryParseSample(line, out message);
    }

    private static bool TryParseEvent(string body, out TelemetryMessage? message)
    {
        message = null;
        if (body.Length == 0)
        {
            return false;
        }

        if (body.StartsWith(StatePrefix, StringComparison.OrdinalIgnoreCase))
        {
            if (!TryParseState(body[StatePrefix.Length..], out var state))
            {
                return false;
            }
            message = new DeviceEvent("STATE", state);
            return true;
        }

        message = new DeviceEvent(body.ToUpperInvariant());
        return true;
    }

    private static bool TryParseSample(string line, out TelemetryMessage? message)
    {
        message = null;
        var fields = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);

        foreach (string part in line.Split(','))
        {
            int colon = part.IndexOf(':');
            if (colon <= 0)
            {
                return false;
            }
            fields[part[..colon].Trim()] = part[(colon + 1)..].Trim();
        }

        if (fields.TryGetValue("DIST", out string? dist) && TryParseReading(dist, out double? distance) &&
            fields.TryGetValue("TEMP", out string? temp) && TryParseReading(temp, out double? temperature) &&
            fields.TryGetValue("STATE", out string? stateText) && TryParseState(stateText, out var state))
        {
            message = new TelemetrySample(distance, temperature, state);
            return true;
        }

        return false;
    }

    private static bool TryParseReading(string text, out double? value)
    {
        value = null;
        if (text.Equals("NA", StringComparison.OrdinalIgnoreCase))
        {
            return true;
        }

        if (double.TryParse(text, NumberStyles.Float, CultureInfo.InvariantCulture, out double parsed) && double.IsFinite(parsed))
        {
            value = parsed;
            return true;
        }

        return false;
    }

    private static bool TryParseState(string text, out AlarmState state)
    {
        switch (text.Trim().ToUpperInvariant())
        {
            case "IDLE": state = AlarmState.Idle; return true;
            case "NORMAL": state = AlarmState.Normal; return true;
            case "HOT": state = AlarmState.Hot; return true;
            case "COLD": state = AlarmState.Cold; return true;
            default: state = default; return false;
        }
    }
}
