using System.Windows;
using AdhDashboard.Sources;
using AdhDashboard.ViewModels;

namespace AdhDashboard;

/// <summary>Composition root: picks the data source and wires it to the window.</summary>
public partial class App : Application
{
    private readonly CancellationTokenSource _shutdown = new();

    protected override async void OnStartup(StartupEventArgs e)
    {
        base.OnStartup(e);

        var options = AppOptions.Parse(e.Args);
        ITelemetrySource source = options.UseMock
            ? new MockTelemetrySource()
            : new NetworkTelemetrySource(options.Host, options.Port);

        var viewModel = new DashboardViewModel(source.Description);
        var window = new MainWindow { DataContext = viewModel };
        window.Closed += (_, _) => _shutdown.Cancel();
        window.Show();

        await viewModel.RunAsync(source, _shutdown.Token);
    }

    protected override void OnExit(ExitEventArgs e)
    {
        _shutdown.Cancel();
        _shutdown.Dispose();
        base.OnExit(e);
    }
}
