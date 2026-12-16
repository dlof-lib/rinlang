// Acme.cs — دوال C# للمكتبة acme (مضيف .NET): تُسجَّل قبل إنشاء الجلسة، ثم تُستدعى كـ acme.csVersion().
// تحتاج bindings/dotnet/Indsin.Library.cs وتحميل مكتبة المحرّك الأصلية (librin_indsin / rin_indsin.dll).
using Indsin;

public sealed class AcmeCs : IndsinLibrary
{
    public override string Name => "acme";

    protected override void Register(IndsinLibraryBuilder lib)
    {
        lib.Function("csVersion", args => Json.String(".NET " + System.Environment.Version));
        lib.Function("sum", args => Json.Number(Json.Sum(args)));
    }
}
