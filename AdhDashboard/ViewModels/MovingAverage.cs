namespace AdhDashboard.ViewModels;

/// <summary>Fixed-window moving average used to smooth the noisy ultrasonic readings.</summary>
public sealed class MovingAverage
{
    private readonly Queue<double> _window = new();
    private readonly int _size;
    private double _sum;

    public MovingAverage(int size)
    {
        ArgumentOutOfRangeException.ThrowIfLessThan(size, 1);
        _size = size;
    }

    public double Add(double value)
    {
        _window.Enqueue(value);
        _sum += value;
        if (_window.Count > _size)
        {
            _sum -= _window.Dequeue();
        }
        return _sum / _window.Count;
    }

    public void Reset()
    {
        _window.Clear();
        _sum = 0;
    }
}
