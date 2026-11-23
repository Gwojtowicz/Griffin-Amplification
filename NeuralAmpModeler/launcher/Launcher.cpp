// Griffin Amplification launcher (1.83.0).
//
// The Windows download ships two builds of the app:
//   bin\Griffin Amplification AVX2.exe        built for AVX2 + FMA (faster; most CPUs from 2013 on)
//   bin\Griffin Amplification Compatible.exe  plain x64 (SSE2); runs on any 64-bit CPU
// An AVX2 build crashes at once on a CPU without AVX2 (many Pentium, Celeron and Atom chips up to
// about 2021), so this small exe, which is built without AVX2, checks the CPU and starts the right
// one. It passes on its command line and exits. "--compatible" forces the Compatible build.
//
// Build: see scripts\make-windows-package.ps1 (cl /O2 /MT, no /arch flag).

#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <intrin.h>
#include <string>

// Everything /arch:AVX2 lets MSVC use: AVX, AVX2, FMA3, F16C, BMI1/2, LZCNT, MOVBE, and the OS has
// to save the 256-bit registers (OSXSAVE + XCR0 bits 1 and 2). Every CPU with AVX2 has the rest.
static bool CpuRunsAvx2Build()
{
  int r[4];
  __cpuid(r, 0);
  const int maxLeaf = r[0];
  if (maxLeaf < 7)
    return false;
  __cpuid(r, 1);
  const unsigned ecx1 = static_cast<unsigned>(r[2]);
  const bool fma = (ecx1 >> 12) & 1, movbe = (ecx1 >> 22) & 1, osxsave = (ecx1 >> 27) & 1,
             avx = (ecx1 >> 28) & 1, f16c = (ecx1 >> 29) & 1;
  if (!(fma && movbe && osxsave && avx && f16c))
    return false;
  if ((_xgetbv(0) & 6) != 6)
    return false;
  __cpuidex(r, 7, 0);
  const unsigned ebx7 = static_cast<unsigned>(r[1]);
  const bool bmi1 = (ebx7 >> 3) & 1, avx2 = (ebx7 >> 5) & 1, bmi2 = (ebx7 >> 8) & 1;
  if (!(bmi1 && avx2 && bmi2))
    return false;
  __cpuid(r, 0x80000000);
  if (static_cast<unsigned>(r[0]) < 0x80000001u)
    return false;
  __cpuid(r, 0x80000001);
  const bool lzcnt = (static_cast<unsigned>(r[2]) >> 5) & 1;
  return lzcnt;
}

static bool FileExists(const std::wstring& path)
{
  const DWORD a = GetFileAttributesW(path.c_str());
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// The command line after this exe's own name (argv[0]), as typed.
static std::wstring ArgsAfterProgramName()
{
  const wchar_t* p = GetCommandLineW();
  if (*p == L'"')
  {
    ++p;
    while (*p && *p != L'"')
      ++p;
    if (*p)
      ++p;
  }
  else
  {
    while (*p && *p != L' ' && *p != L'\t')
      ++p;
  }
  while (*p == L' ' || *p == L'\t')
    ++p;
  return p;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
  wchar_t self[MAX_PATH * 4];
  const DWORD n = GetModuleFileNameW(nullptr, self, static_cast<DWORD>(sizeof(self) / sizeof(self[0])));
  if (n == 0 || n >= sizeof(self) / sizeof(self[0]))
    return 1;
  std::wstring dir(self, n);
  dir.erase(dir.find_last_of(L"\\/") + 1);

  std::wstring args = ArgsAfterProgramName();
  bool forceCompatible = false;
  const std::wstring flag = L"--compatible";
  const size_t at = args.find(flag);
  if (at != std::wstring::npos)
  {
    forceCompatible = true;
    args.erase(at, flag.size());
  }

  const std::wstring avx2 = dir + L"bin\\Griffin Amplification AVX2.exe";
  const std::wstring compat = dir + L"bin\\Griffin Amplification Compatible.exe";
  std::wstring exe = (!forceCompatible && CpuRunsAvx2Build() && FileExists(avx2)) ? avx2 : compat;
  if (!FileExists(exe))
  {
    MessageBoxW(nullptr,
                L"Couldn't find the app in the \"bin\" folder next to this launcher.\n\n"
                L"Unzip the whole download and keep the \"bin\" folder next to Griffin Amplification.exe.",
                L"Griffin Amplification", MB_OK | MB_ICONERROR);
    return 1;
  }

  std::wstring cmd = L"\"" + exe + L"\"";
  if (!args.empty())
    cmd += L" " + args;
  STARTUPINFOW si = {};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi = {};
  if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
  {
    wchar_t msg[512];
    wsprintfW(msg, L"Couldn't start Griffin Amplification (Windows error %lu).", GetLastError());
    MessageBoxW(nullptr, msg, L"Griffin Amplification", MB_OK | MB_ICONERROR);
    return 1;
  }
  // Let the app take the foreground (it was started by the process the user clicked).
  AllowSetForegroundWindow(pi.dwProcessId);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return 0;
}
