using System;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
using System.Text;

// Read the Unicode COM contract explicitly; automation adapters may use the host ANSI code page.
public static class BanapigShortcutReader {
    [ComImport, Guid("00021401-0000-0000-C000-000000000046")]
    private class ShellLink { }
    [ComImport, Guid("000214F9-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    private interface IShellLinkW {
        void GetPath([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder path,int count,IntPtr findData,uint flags);
        void GetIDList(out IntPtr list);
        void SetIDList(IntPtr list);
        void GetDescription([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder text,int count);
        void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string text);
        void GetWorkingDirectory([Out, MarshalAs(UnmanagedType.LPWStr)] StringBuilder path,int count);
    }
    public static string[] Read(string path) {
        object link=new ShellLink();
        try {
            ((IPersistFile)link).Load(path,0);
            var unicode=(IShellLinkW)link;
            var target=new StringBuilder(32768);var working=new StringBuilder(32768);
            unicode.GetPath(target,target.Capacity,IntPtr.Zero,4);
            unicode.GetWorkingDirectory(working,working.Capacity);
            return new[]{target.ToString(),working.ToString()};
        } finally { Marshal.FinalReleaseComObject(link); }
    }
}
