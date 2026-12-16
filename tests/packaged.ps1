# Exercise only windows owned by the copies extracted by tools/package_windows.py.
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path $PSScriptRoot -Parent)
if (-not ('SnowrestPackagedTest' -as [type])) {
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class SnowrestPackagedTest {
    [StructLayout(LayoutKind.Sequential)]
    public struct Rect { public int left,top,right,bottom; }
    [DllImport("user32.dll",CharSet=CharSet.Unicode)]
    public static extern IntPtr FindWindow(string cls,string title);
    public static IntPtr Find() {return FindWindow("Snowrest.Control.11",null);}
    public static void Open(IntPtr w,int pid) {
        if (!Owns(w,pid))throw new Exception("Invalid test owner");
        IntPtr result;
        SendMessageTimeoutW(w,0x8002,IntPtr.Zero,IntPtr.Zero,2,3000,out result);
    }
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr w);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr w,out Rect r);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr w,out uint id);
    [DllImport("user32.dll")] static extern IntPtr SendMessageTimeoutW(IntPtr h,uint m,IntPtr w,IntPtr l,uint f,uint timeout,out IntPtr result);
    public static bool Owns(IntPtr w,int pid) {
        uint owner;return w!=IntPtr.Zero && GetWindowThreadProcessId(w,out owner)!=0 && owner==pid;
    }
    public static void Click(IntPtr w,int pid,int px,int py) {
        Rect r;
        if (!Owns(w,pid) || !IsWindowVisible(w) || !GetClientRect(w,out r) || r.right<200 || r.bottom<300)
            throw new Exception("No valid test window.");
        int x=px*r.right/516,y=py*r.bottom/740;
        IntPtr result;
        IntPtr p=(IntPtr)(x+(y<<16));
        if (SendMessageTimeoutW(w,0x201,(IntPtr)1,p,2,3000,out result)==IntPtr.Zero ||
            SendMessageTimeoutW(w,0x202,IntPtr.Zero,p,2,3000,out result)==IntPtr.Zero)
            throw new Exception("Control did not respond.");
    }
}
'@
}
if([SnowrestPackagedTest]::Find() -ne 0) { throw 'End the existing Snowrest session before this test.' }
foreach ($arch in @('x64','x86')) {
    $path=(Resolve-Path ".build/1.1.0/extracted-$arch/Snowrest.exe").Path
    $process=Start-Process -FilePath $path -PassThru -WindowStyle Hidden
    try {
        $end=[DateTime]::UtcNow.AddSeconds(10)
        do {
            Start-Sleep -Milliseconds 150
            $w=[SnowrestPackagedTest]::Find()
            if ($process.HasExited){throw "Packaged app exited $arch $($process.ExitCode)"}
        } while(( -not [SnowrestPackagedTest]::Owns($w,$process.Id)) -and [DateTime]::UtcNow -lt $end)
        Start-Sleep -Milliseconds 1100
        if(-not [SnowrestPackagedTest]::IsWindowVisible($w)) {
            [SnowrestPackagedTest]::Open($w,$process.Id)
        }
        [SnowrestPackagedTest]::Click($w,$process.Id,415,706)
        [SnowrestPackagedTest]::Click($w,$process.Id,415,706)
        [SnowrestPackagedTest]::Click($w,$process.Id,480,33)
        if([SnowrestPackagedTest]::IsWindowVisible($w)){throw 'Did not hide to tray'}
        $second=Start-Process -FilePath $path -PassThru -WindowStyle Hidden
        if (-not $second.WaitForExit(5000) -or $second.ExitCode -ne 0){ throw 'Second launch failed' }
        Start-Sleep -Milliseconds 450
        if(-not [SnowrestPackagedTest]::IsWindowVisible($w)){throw 'Could not reopen panel'}
        [SnowrestPackagedTest]::Click($w,$process.Id,49,706)
        if(-not $process.WaitForExit(5000) -or $process.ExitCode -ne 0) {throw "Bad exit $arch $($process.ExitCode)"}
        Write-Output "OK   $arch from ZIP, pause, resume, hide, single instance, reopen, exit"
    } finally {
        if (-not $process.HasExited -and $process.Path -eq $path) { Stop-Process -InputObject $process }
        $process.Dispose()
    }
}
