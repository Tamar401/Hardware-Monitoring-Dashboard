namespace AdhDashboard.Models;

/// <summary>Alarm state reported by the firmware (see projectCL/Core/Inc/app_types.h).</summary>
public enum AlarmState
{
    Idle,     // no object nearby          - LED off
    Normal,   // object close, temp normal - LED on
    Hot,      // object close, too hot     - fast blink
    Cold,     // object close, too cold    - slow blink
}

/// <summary>One parsed line of the device protocol.</summary>
public abstract record TelemetryMessage;

/// <summary>Periodic sample. A null reading means the sensor reported "NA".</summary>
public sealed record TelemetrySample(double? DistanceCm, double? TemperatureC, AlarmState State) : TelemetryMessage;

/// <summary>Event line, e.g. "EVT:BOOT" or "EVT:STATE:HOT".</summary>
public sealed record DeviceEvent(string Name, AlarmState? State = null) : TelemetryMessage;
