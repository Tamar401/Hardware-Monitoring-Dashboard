using System.Collections.ObjectModel;
using System.Globalization;
using System.Windows.Media;
using System.Windows.Threading;
using AdhDashboard.Models;
using AdhDashboard.Protocol;
using AdhDashboard.Sources;

namespace AdhDashboard.ViewModels;

/// <summary>
/// Turns the raw line stream into display state. Must be created and run on the UI thread.
/// </summary>
public sealed class DashboardViewModel : ObservableObject
{
    private const int DistanceFilterSize = 5;          // 0.5 s at 10 Hz
    private const int MaxEventLogEntries = 100;
    private static readonly TimeSpan StaleDataTimeout = TimeSpan.FromSeconds(2);

    private static readonly Brush GrayBrush = Frozen("#9E9E9E");
    private static readonly Brush GreenBrush = Frozen("#4CAF50");
    private static readonly Brush RedBrush = Frozen("#F44336");
    private static readonly Brush BlueBrush = Frozen("#2196F3");
    private static readonly Brush AmberBrush = Frozen("#FFC107");

    private readonly MovingAverage _distanceFilter = new(DistanceFilterSize);
    private readonly SynchronizationContext _uiContext;
    private readonly DispatcherTimer _staleTimer;

    private ConnectionStatus _connection = ConnectionStatus.Connecting;
    private DateTime _lastSampleUtc = DateTime.MinValue;

    private string _connectionText = "Connecting...";
    private Brush _connectionBrush = AmberBrush;
    private string _distanceText = "--";
    private double _distanceValue;
    private string _temperatureText = "--";
    private string _stateText = "--";
    private string _stateDescription = "Waiting for data";
    private Brush _stateBrush = GrayBrush;

    public DashboardViewModel(string sourceDescription)
    {
        SourceDescription = sourceDescription;
        _uiContext = SynchronizationContext.Current
            ?? throw new InvalidOperationException("DashboardViewModel must be created on the UI thread.");

        _staleTimer = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(500) };
        _staleTimer.Tick += (_, _) => UpdateConnectionDisplay();
        _staleTimer.Start();
    }

    public string SourceDescription { get; }
    public ObservableCollection<string> Events { get; } = [];

    public string ConnectionText { get => _connectionText; private set => SetField(ref _connectionText, value); }
    public Brush ConnectionBrush { get => _connectionBrush; private set => SetField(ref _connectionBrush, value); }
    public string DistanceText { get => _distanceText; private set => SetField(ref _distanceText, value); }
    public double DistanceValue { get => _distanceValue; private set => SetField(ref _distanceValue, value); }
    public string TemperatureText { get => _temperatureText; private set => SetField(ref _temperatureText, value); }
    public string StateText { get => _stateText; private set => SetField(ref _stateText, value); }
    public string StateDescription { get => _stateDescription; private set => SetField(ref _stateDescription, value); }
    public Brush StateBrush { get => _stateBrush; private set => SetField(ref _stateBrush, value); }

    /// <summary>Consumes the source until cancelled. Never throws.</summary>
    public async Task RunAsync(ITelemetrySource source, CancellationToken ct)
    {
        source.StatusChanged += OnStatusChanged;
        try
        {
            // The awaits resume on the UI thread, so Apply() can touch bound properties directly.
            await foreach (string line in source.ReadLinesAsync(ct))
            {
                if (TelemetryParser.TryParse(line, out var message))
                {
                    Apply(message);
                }
            }
        }
        catch (OperationCanceledException) when (ct.IsCancellationRequested)
        {
            // window closed
        }
        catch (Exception ex)
        {
            ConnectionText = $"Error: {ex.Message}";
            ConnectionBrush = RedBrush;
            AddEvent($"Reader stopped: {ex.Message}");
        }
        finally
        {
            source.StatusChanged -= OnStatusChanged;
            _staleTimer.Stop();
        }
    }

    private void Apply(TelemetryMessage message)
    {
        switch (message)
        {
            case TelemetrySample sample:
                ApplySample(sample);
                break;
            case DeviceEvent { Name: "STATE", State: { } state }:
                AddEvent($"Alarm state -> {state.ToString().ToUpperInvariant()}");
                break;
            case DeviceEvent { Name: "BOOT" }:
                AddEvent("Device booted");
                break;
            case DeviceEvent other:
                AddEvent($"Device event: {other.Name}");
                break;
        }
    }

    private void ApplySample(TelemetrySample sample)
    {
        _lastSampleUtc = DateTime.UtcNow;
        UpdateConnectionDisplay();

        if (sample.DistanceCm is { } distance)
        {
            double smoothed = _distanceFilter.Add(distance);
            DistanceText = $"{smoothed.ToString("F1", CultureInfo.InvariantCulture)} cm";
            DistanceValue = smoothed;
        }
        else
        {
            _distanceFilter.Reset();
            DistanceText = "No echo (out of range)";
            DistanceValue = 0;
        }

        TemperatureText = sample.TemperatureC is { } temperature
            ? $"{temperature.ToString("F1", CultureInfo.InvariantCulture)} °C"
            : "Sensor error";

        (StateText, StateDescription, StateBrush) = sample.State switch
        {
            AlarmState.Normal => ("NORMAL", "Object close - temperature OK (LED on)", GreenBrush),
            AlarmState.Hot => ("HOT", "Object close - too hot! (fast blink)", RedBrush),
            AlarmState.Cold => ("COLD", "Object close - too cold! (slow blink)", BlueBrush),
            _ => ("IDLE", "No object nearby (LED off)", GrayBrush),
        };
    }

    private void OnStatusChanged(ConnectionStatus status, string? detail)
    {
        // Raised on a background thread - marshal to the UI thread.
        _uiContext.Post(_ =>
        {
            if (status != _connection && status == ConnectionStatus.Disconnected)
            {
                AddEvent($"Disconnected{(detail is null ? "" : $": {detail}")}");
            }
            else if (status != _connection && status == ConnectionStatus.Connected)
            {
                AddEvent($"Connected to {SourceDescription}");
            }

            _connection = status;
            UpdateConnectionDisplay();
        }, null);
    }

    private void UpdateConnectionDisplay()
    {
        (ConnectionText, ConnectionBrush) = _connection switch
        {
            ConnectionStatus.Connected when DateTime.UtcNow - _lastSampleUtc > StaleDataTimeout
                => ($"Connected to {SourceDescription} - no data from device", AmberBrush),
            ConnectionStatus.Connected => ($"Live - {SourceDescription}", GreenBrush),
            ConnectionStatus.Connecting => ($"Connecting to {SourceDescription}...", AmberBrush),
            _ => ($"Disconnected from {SourceDescription} - retrying...", RedBrush),
        };
    }

    private void AddEvent(string text)
    {
        Events.Insert(0, $"{DateTime.Now:HH:mm:ss}  {text}");
        while (Events.Count > MaxEventLogEntries)
        {
            Events.RemoveAt(Events.Count - 1);
        }
    }

    private static Brush Frozen(string hex)
    {
        var brush = new SolidColorBrush((Color)ColorConverter.ConvertFromString(hex));
        brush.Freeze();
        return brush;
    }
}
