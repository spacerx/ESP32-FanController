param(
    [Parameter(Mandatory = $true)][string]$IdfPath,
    [Parameter(Mandatory = $true)][string]$FirmwareDir,
    [Parameter(Mandatory = $true)][string]$BuildDir,
    [Parameter(Mandatory = $true)][string]$SerialPort,
    [Parameter(Mandatory = $true)]
    [ValidateSet('flash-monitor', 'monitor')][string]$Action
)

$python = Join-Path $env:IDF_PYTHON_ENV_PATH 'Scripts\python.exe'
$idfScript = Join-Path $IdfPath 'tools\idf.py'

foreach ($path in @($python, $idfScript)) {
    if (-not (Test-Path -LiteralPath $path)) {
        Write-Error "Required ESP-IDF file not found: $path"
        exit 1
    }
}

if (-not (Test-Path -LiteralPath $FirmwareDir -PathType Container)) {
    Write-Error "Firmware directory not found: $FirmwareDir"
    exit 1
}

if (-not (Test-Path -LiteralPath $BuildDir -PathType Container)) {
    Write-Error "Build directory not found: $BuildDir"
    exit 1
}

if ($Action -eq 'flash-monitor') {
    $idfActions = 'flash monitor'
} else {
    $idfActions = 'monitor'
}

# Create the command line using Windows-compatible quoting.
$commandLine = '"{0}" -C "{1}" -B "{2}" -p "{3}" {4}' -f `
    $idfScript, $FirmwareDir, $BuildDir, $SerialPort, $idfActions

if (-not ('EspIdfChildJob.Native' -as [type])) {
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;

namespace EspIdfChildJob {
    public static class Native {
        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
        public struct STARTUPINFO {
            public uint cb;
            public string lpReserved;
            public string lpDesktop;
            public string lpTitle;
            public uint dwX, dwY, dwXSize, dwYSize;
            public uint dwXCountChars, dwYCountChars;
            public uint dwFillAttribute, dwFlags;
            public short wShowWindow, cbReserved2;
            public IntPtr lpReserved2;
            public IntPtr hStdInput, hStdOutput, hStdError;
        }

        [StructLayout(LayoutKind.Sequential)]
        public struct PROCESS_INFORMATION {
            public IntPtr hProcess;
            public IntPtr hThread;
            public uint dwProcessId;
            public uint dwThreadId;
        }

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
            public ulong ReadOperationCount, WriteOperationCount, OtherOperationCount;
            public ulong ReadTransferCount, WriteTransferCount, OtherTransferCount;
        }

        [StructLayout(LayoutKind.Sequential)]
        public struct EXTENDED_LIMIT_INFORMATION {
            public BASIC_LIMIT_INFORMATION BasicLimitInformation;
            public IO_COUNTERS IoInfo;
            public UIntPtr ProcessMemoryLimit, JobMemoryLimit;
            public UIntPtr PeakProcessMemoryUsed, PeakJobMemoryUsed;
        }

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        public static extern IntPtr CreateJobObject(IntPtr attributes, string name);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool SetInformationJobObject(
            IntPtr job, int infoClass,
            ref EXTENDED_LIMIT_INFORMATION info, uint length);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        public static extern bool CreateProcess(
            string applicationName, StringBuilder commandLine,
            IntPtr processAttributes, IntPtr threadAttributes,
            bool inheritHandles, uint creationFlags, IntPtr environment,
            string currentDirectory, ref STARTUPINFO startupInfo,
            out PROCESS_INFORMATION processInformation);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool AssignProcessToJobObject(IntPtr job, IntPtr process);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern uint ResumeThread(IntPtr thread);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern uint WaitForSingleObject(IntPtr handle, uint milliseconds);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool GetExitCodeProcess(IntPtr process, out uint exitCode);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool TerminateProcess(IntPtr process, uint exitCode);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool CloseHandle(IntPtr handle);

        [DllImport("kernel32.dll")]
        public static extern IntPtr GetStdHandle(int standardHandle);
    }
}
'@
}

$job = [EspIdfChildJob.Native]::CreateJobObject([IntPtr]::Zero, $null)
if ($job -eq [IntPtr]::Zero) {
    throw "CreateJobObject failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
}

$limit = New-Object EspIdfChildJob.Native+EXTENDED_LIMIT_INFORMATION
$limit.BasicLimitInformation.LimitFlags = 0x00002000 # KILL_ON_JOB_CLOSE
$limitSize = [Runtime.InteropServices.Marshal]::SizeOf($limit)

if (-not [EspIdfChildJob.Native]::SetInformationJobObject($job, 9, [ref]$limit, $limitSize)) {
    $errorCode = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
    [void][EspIdfChildJob.Native]::CloseHandle($job)
    throw "SetInformationJobObject failed: $errorCode"
}

$startup = New-Object EspIdfChildJob.Native+STARTUPINFO
$startup.cb = [Runtime.InteropServices.Marshal]::SizeOf($startup)
$startup.dwFlags = 0x00000100 # STARTF_USESTDHANDLES
$startup.hStdInput = [EspIdfChildJob.Native]::GetStdHandle(-10)
$startup.hStdOutput = [EspIdfChildJob.Native]::GetStdHandle(-11)
$startup.hStdError = [EspIdfChildJob.Native]::GetStdHandle(-12)

$processInfo = New-Object EspIdfChildJob.Native+PROCESS_INFORMATION
$mutableCommandLine = New-Object System.Text.StringBuilder (('"{0}" {1}' -f $python, $commandLine))
$CREATE_SUSPENDED = 0x00000004
$CREATE_UNICODE_ENVIRONMENT = 0x00000400

try {
    $created = [EspIdfChildJob.Native]::CreateProcess(
        $python, $mutableCommandLine,
        [IntPtr]::Zero, [IntPtr]::Zero, $true,
        ($CREATE_SUSPENDED -bor $CREATE_UNICODE_ENVIRONMENT),
        [IntPtr]::Zero, $FirmwareDir, [ref]$startup, [ref]$processInfo)

    if (-not $created) {
        throw "CreateProcess failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
    }

    # Assign the suspended idf.py process before it can create any children.
    if (-not [EspIdfChildJob.Native]::AssignProcessToJobObject($job, $processInfo.hProcess)) {
        $errorCode = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
        [void][EspIdfChildJob.Native]::TerminateProcess($processInfo.hProcess, 1)
        throw "AssignProcessToJobObject failed: $errorCode"
    }

    if ([EspIdfChildJob.Native]::ResumeThread($processInfo.hThread) -eq 0xFFFFFFFF) {
        $errorCode = [Runtime.InteropServices.Marshal]::GetLastWin32Error()
        [void][EspIdfChildJob.Native]::TerminateProcess($processInfo.hProcess, 1)
        throw "ResumeThread failed: $errorCode"
    }

    # Wait for idf.py. If Visual Studio stops this PowerShell process,
    # Windows closes the job handle and kills all remaining job processes.
    [void][EspIdfChildJob.Native]::WaitForSingleObject($processInfo.hProcess, 0xFFFFFFFF)
    [uint32]$nativeExitCode = 1
    [void][EspIdfChildJob.Native]::GetExitCodeProcess($processInfo.hProcess, [ref]$nativeExitCode)
    exit ([int]$nativeExitCode)
}
finally {
    if ($processInfo.hThread -ne [IntPtr]::Zero) {
        [void][EspIdfChildJob.Native]::CloseHandle($processInfo.hThread)
    }
    if ($processInfo.hProcess -ne [IntPtr]::Zero) {
        [void][EspIdfChildJob.Native]::CloseHandle($processInfo.hProcess)
    }
    if ($job -ne [IntPtr]::Zero) {
        [void][EspIdfChildJob.Native]::CloseHandle($job)
    }
}
