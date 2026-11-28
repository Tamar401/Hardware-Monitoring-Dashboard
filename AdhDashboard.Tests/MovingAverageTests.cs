using AdhDashboard.ViewModels;

namespace AdhDashboard.Tests;

public class MovingAverageTests
{
    [Fact]
    public void AveragesOnlyTheLastNValues()
    {
        var filter = new MovingAverage(3);
        Assert.Equal(10, filter.Add(10));
        Assert.Equal(15, filter.Add(20));
        Assert.Equal(20, filter.Add(30));
        Assert.Equal(30, filter.Add(40));   // 10 dropped: (20+30+40)/3
    }

    [Fact]
    public void ResetStartsFresh()
    {
        var filter = new MovingAverage(3);
        filter.Add(100);
        filter.Add(100);
        filter.Reset();
        Assert.Equal(7, filter.Add(7));
    }

    [Fact]
    public void RejectsInvalidSize()
    {
        Assert.Throws<ArgumentOutOfRangeException>(() => new MovingAverage(0));
    }
}
