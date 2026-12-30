param(
    [Parameter(Mandatory = $true)]
    [string]$IdfPath,

    [Parameter(Mandatory = $true)]
    [string]$FirmwareDir,

    [Parameter(Mandatory = $true)]
    [string]$BuildDir,

    [Parameter(Mandatory = $true)]
    [string]$SerialPort,

    [Parameter(Mandatory = $true)]
    [ValidateSet('flash-monitor', 'monitor')]
    [string]$Action
)

$python = Join-Path $env:IDF_PYTHON_ENV_PATH 'Scripts\python.exe'
$idfScript = Join-Path $IdfPath 'tools\idf.py'

if (-not (Test-Path $python)) {
    Write-Error "ESP-IDF Python not found: $python"
    exit 1
}
if (-not (Test-Path $idfScript)) {
    Write-Error "idf.py not found: $idfScript"
    exit 1
}

# A Windows Job Object ties the idf.py process and its descendants together.
# KILL_ON_JOB_CLOSE makes Windows terminate remaining job processes when
# this PowerShell process is stopped by Visual Studio.
if (-not ('EspIdfJob.NativeMethods' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
namespace EspIdfJob {
    public static class NativeMethods {
        [StructLayout(LayoutKind.Sequential)]
        public struct BASIC_LIMIT_INFORMATION {
            public long PerProcessUserTimeLimit;
            public long PerJobUserTimeLimit;
            public uint LimitFlags;
            public UIntPtr MinimumWorkingSetSize;
            public UIntPtr MaximumWorkingSetSize;
            public uint ActiveProcessLimit;
            public UIntPtr Affinity;
            public uint PriorityClass;
            public uint SchedulingClass;
        }
        [StructLayout(LayoutKind.Sequential)]
        public struct IO_COUNTERS {
            public ulong ReadOperationCount;
            public ulong WriteOperationCount;
            public ulong OtherOperationCount;
            public ulong ReadTransferCount;
            public ulong WriteTransferCount;
            public ulong OtherTransferCount;
        }
        [StructLayout(LayoutKind.Sequential)]
        public struct EXTENDED_LIMIT_INFORMATION {
            public BASIC_LIMIT_INFORMATION BasicLimitInformation;
            public IO_COUNTERS IoInfo;
            public UIntPtr ProcessMemoryLimit;
            public UIntPtr JobMemoryLimit;
            public UIntPtr PeakProcessMemoryUsed;
            public UIntPtr PeakJobMemoryUsed;
        }
        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        public static extern IntPtr CreateJobObject(IntPtr attributes, string name);
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool SetInformationJobObject(
            IntPtr job, int infoClass,
            ref EXTENDED_LIMIT_INFORMATION info, uint length);
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern IntPtr GetCurrentProcess();
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);
        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool CloseHandle(IntPtr handle);
    }
}
'@
}

$job = [EspIdfJob.NativeMethods]::CreateJobObject([IntPtr]::Zero, $null)
if ($job -eq [IntPtr]::Zero) {
    throw "CreateJobObject failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
}

$limit = New-Object EspIdfJob.NativeMethods+EXTENDED_LIMIT_INFORMATION
$limit.BasicLimitInformation.LimitFlags = 0x00002000 # KILL_ON_JOB_CLOSE
$size = [Runtime.InteropServices.Marshal]::SizeOf($limit)
if (-not [EspIdfJob.NativeMethods]::SetInformationJobObject($job, 9, [ref]$limit, $size)) {
    $err = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
    [void][EspIdfJob.NativeMethods]::CloseHandle($job)
    throw "SetInformationJobObject failed: $err"
}
# Assign this PowerShell process BEFORE starting idf.py. Child processes
# inherit the job membership, so Visual Studio stopping PowerShell also
# causes Windows to terminate the complete IDF process tree.
if (-not [EspIdfJob.NativeMethods]::AssignProcessToJobObject(
        $job, [EspIdfJob.NativeMethods]::GetCurrentProcess())) {
    $err = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
    [void][EspIdfJob.NativeMethods]::CloseHandle($job)
    throw "Assigning PowerShell to Job Object failed: $err"
}

if ($Action -eq 'flash-monitor') {
    $idfActions = @('flash', 'monitor')
} else {
    $idfActions = @('monitor')
}

$arguments = @(
    "`"$idfScript`"",
    '-C', "`"$FirmwareDir`"",
    '-B', "`"$BuildDir`"",
    '-p', "`"$SerialPort`""
) + $idfActions

$startInfo = New-Object System.Diagnostics.ProcessStartInfo
$startInfo.FileName = $python
$startInfo.Arguments = $arguments -join ' '
$startInfo.UseShellExecute = $false
$startInfo.CreateNoWindow = $false

$process = New-Object System.Diagnostics.Process
$process.StartInfo = $startInfo

try {
    [void]$process.Start()
    $process.WaitForExit()
    $exitCode = $process.ExitCode
}
finally {
    $process.Dispose()
    # Closing the job handle also cleans up any surviving descendants.
    [void][EspIdfJob.NativeMethods]::CloseHandle($job)
}

exit $exitCode
