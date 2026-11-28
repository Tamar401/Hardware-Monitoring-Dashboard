namespace AdhServer;

internal static class Log
{
    private static readonly object Gate = new();

    public static void Info(string message) => Write(message, ConsoleColor.Gray);
    public static void Warn(string message) => Write(message, ConsoleColor.Yellow);

    private static void Write(string message, ConsoleColor color)
    {
        lock (Gate)
        {
            Console.ForegroundColor = color;
            Console.WriteLine($"[{DateTime.Now:HH:mm:ss}] {message}");
            Console.ResetColor();
        }
    }
}
