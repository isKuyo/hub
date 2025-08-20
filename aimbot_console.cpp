#include <Windows.h>
#include <vector>
#include <string>
#include <iostream>
#include <TlHelp32.h>
#include <tchar.h>
#include <unordered_map>
#include <thread>
#include <mutex>
#include <atomic>
#include <algorithm>
#include <unordered_set>
#include <xmmintrin.h>
#include <emmintrin.h>
#include <smmintrin.h>
#include <d3d11.h>
#include <map>
#include <sstream>
#include <iomanip>
#include <fstream>
#include <ctime>
#include <shlobj.h>
#include <array>
#include <conio.h>

using namespace std;

std::string MemoryLogs = "";

// Move enum TargetBone outside class, fix member declaration
enum TargetBone {
    NECK = 0,
    LEFT_NECK,
    RIGHT_NECK,
    LEFT_SHOULDER,
    RIGHT_SHOULDER
};

class tenzomem
{
public:
    DWORD ProcessId = 0;
    std::map<DWORD_PTR, std::pair<std::vector<BYTE>, std::vector<BYTE>>> originalValues;
    std::mutex valueMutex;
    HANDLE ProcessHandle = nullptr;
    std::unordered_map<DWORD_PTR, int> modifiedAoBs;
    std::vector<BYTE> ScanAimbot = { 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', '?', 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xA5, 0x43 };
    std::mutex addressMutex;
    std::unordered_map<DWORD_PTR, std::tuple<DWORD_PTR, DWORD_PTR, int, int>> allEntity;
    std::atomic<bool> IsAimbotOn = false;
    std::vector<std::shared_ptr<std::atomic<bool>>> runFlags;
    std::atomic<bool> aimbotRunning = false;
    std::atomic<bool> stopAllThreads = false; // Global flag to stop all threads
    // Menu variables
    TargetBone selectedBone = NECK;
    int drag_threshold = 10;
    bool ignoreKnocked = true;
    bool ignoreBots = false;
    std::mutex aliveMutex;
    int playersAlive = 0;
    int playersDead = 0;
    bool isPlayerInMatch = false;

    bool IsBotValue(const unsigned char BOT[], size_t size, unsigned char target) {
        for (size_t i = 0; i < size; ++i) {
            if (BOT[i] == target) {
                return true;
            }
        }
        return false;
    }

    bool IsNoBot(BYTE value) {
        unsigned char BOT[] = { 0x00, 0x00, 0x00, 0x00 };
        for (auto b : BOT) {
            if (b == value) return false;
        }
        return true;
    }

    void ExtAimbot() {
        stopAllThreads = true;
        IsAimbotOn = false;
        for (auto& flag : runFlags) {
            *flag = false;
        }
        std::vector<std::thread> threads;
        for (auto& flag : runFlags) {
            threads.emplace_back([&flag]() {
                while (*flag) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                });
        }
        for (auto& t : threads) {
            if (t.joinable()) t.join();
        }
        runFlags.clear();

        {
            std::lock_guard<std::mutex> lock(valueMutex);
            originalValues.clear();
            modifiedAoBs.clear();
            allEntity.clear();
        }
        {
            std::lock_guard<std::mutex> lock(aliveMutex);
            playersAlive = 0;
            playersDead = 0;
        }
        if (ProcessHandle != nullptr && ProcessHandle != INVALID_HANDLE_VALUE) {
            CloseHandle(ProcessHandle);
            ProcessHandle = nullptr;
            ProcessId = 0;
        }
        
        if (!this->AttackProcess(GetEmulatorRunning())) {
            cout << "Failed to attach to emulator process!" << endl;
            return;
        }
        if (ProcessHandle == nullptr || ProcessHandle == INVALID_HANDLE_VALUE) {
            cout << "Invalid process handle!" << endl;
            return;
        }
        
        stopAllThreads = false;
        IsAimbotOn = true;
        aimbotRunning = true;

        cout << "Scanning for aimbot patterns..." << endl;
        std::vector<DWORD_PTR> AddressScan;
        
        // Try multiple patterns for better detection
        std::vector<std::vector<BYTE>> testPatterns = {
            { 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00 }, // Simple pattern
            { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF }, // All FF pattern
            { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, // All 00 pattern
            { 0xA5, 0x43 } // End pattern from ScanAimbot
        };
        
        bool patternFound = false;
        for (size_t i = 0; i < testPatterns.size(); i++) {
            AddressScan.clear();
            
            if (this->FindPatternSafe(testPatterns[i].data(), testPatterns[i].size(), AddressScan)) {
                cout << "Pattern " << i + 1 << " found! Addresses: " << AddressScan.size() << endl;
                patternFound = true;
                break;
            }
        }
        
        // If no simple patterns found, try the original complex pattern
        if (!patternFound) {
            AddressScan.clear();
            if (!this->FindPatternSafe(ScanAimbot.data(), ScanAimbot.size(), AddressScan)) {
                cout << "No patterns found in memory!" << endl;
                CloseHandle(ProcessHandle);
                ProcessHandle = nullptr;
                aimbotRunning = false;
                return;
            }
        }

        if (AddressScan.empty()) {
            cout << "No valid addresses found!" << endl;
            CloseHandle(ProcessHandle);
            ProcessHandle = nullptr;
            aimbotRunning = false;
            return;
        }

        int processed_entities = 0;
        cout << "Processing " << AddressScan.size() << " entities..." << endl;
        
        for (auto base : AddressScan) {
            DWORD_PTR botOffset = base + 0x170;
            BYTE botValue;
            SIZE_T bytesRead;
            if (!ReadProcessMemory(ProcessHandle, (LPCVOID)botOffset, &botValue, 1, &bytesRead) || bytesRead != 1) {
                continue;
            }

            if (ignoreBots && !IsNoBot(botValue)) {
                continue;
            }

            DWORD_PTR headOffset;
            switch (selectedBone) {
            case NECK:          headOffset = base + 0xAC; break;
            case LEFT_NECK:     headOffset = base + 0xDC; break;
            case RIGHT_NECK:    headOffset = base + 0xD8; break;
            case LEFT_SHOULDER: headOffset = base + 0xE8; break;
            case RIGHT_SHOULDER:headOffset = base + 0xEC; break;
            default:           headOffset = base + 0xAC; break;
            }

            DWORD_PTR chestOffset = base + 0xA8; // Keep chest offset unchanged

            std::vector<BYTE> headBytes(4), chestBytes(4);
            if (!ReadProcessMemory(ProcessHandle, (LPCVOID)headOffset, headBytes.data(), 4, &bytesRead) || bytesRead != 4 ||
                !ReadProcessMemory(ProcessHandle, (LPCVOID)chestOffset, chestBytes.data(), 4, &bytesRead) || bytesRead != 4) {
                continue;
            }

            {
                std::lock_guard<std::mutex> lock(valueMutex);
                originalValues[base] = std::make_pair(headBytes, chestBytes);
            }

            auto runFlag = std::make_shared<std::atomic<bool>>(true);
            runFlags.push_back(runFlag);

            std::thread(&tenzomem::EntityMonitorNew, this, base, headOffset, chestOffset, runFlag).detach();
            processed_entities++;
        }
        
        cout << "Aimbot initialized with " << processed_entities << " entities!" << endl;
    }

    void SwapValuesIfMatch(DWORD_PTR offset, int expected, int replacement) {
        if (ProcessHandle == nullptr || ProcessHandle == INVALID_HANDLE_VALUE) return;
        int value = 0;
        if (ReadProcessMemory(ProcessHandle, (LPCVOID)(offset), &value, sizeof(value), NULL) && value == expected) {
            WriteProcessMemory(ProcessHandle, (LPVOID)(offset), &replacement, sizeof(replacement), NULL);
        }
    }

    void ToggleAimbot() {
        IsAimbotOn = !IsAimbotOn;
        if (IsAimbotOn) {
            std::cout << "Aimbot ON" << std::endl;
        } else {
            std::cout << "Aimbot OFF" << std::endl;
        }
        if (!IsAimbotOn) {
            aimbotRunning = false;
            stopAllThreads = true;
            for (auto& flag : runFlags) {
                *flag = false;
            }
        }
        else {
            aimbotRunning = true;
            stopAllThreads = false;
        }
    }

    void EntityMonitorNew(DWORD_PTR base, DWORD_PTR headOffset, DWORD_PTR chestOffset, std::shared_ptr<std::atomic<bool>> runFlag) {
        bool wasAlive = false;
        int missedFrames = 0;
        int writeCount = 0; // Contador para logs

        while (*runFlag && !stopAllThreads) {
            if (ProcessHandle == nullptr || ProcessHandle == INVALID_HANDLE_VALUE) {
                break;
            }

            DWORD matchValue = 0;
            BYTE knockByte = 0, deadByte = 0, deadByte1 = 0;

            ReadProcessMemory(ProcessHandle, (LPCVOID)(base + 0xF4), &matchValue, 4, nullptr);
            ReadProcessMemory(ProcessHandle, (LPCVOID)(base + 0x603), &deadByte, 1, nullptr);
            ReadProcessMemory(ProcessHandle, (LPCVOID)(base + 0x604), &deadByte1, 1, nullptr);
            ReadProcessMemory(ProcessHandle, (LPCVOID)(base + 0x603), &knockByte, 1, nullptr);

            bool inMatch = (matchValue != 0);
            bool isAlive = (knockByte == 0x3F);
            bool isKnock = (knockByte == 0x3D && deadByte1 == 0x01);
            bool isDead = (deadByte != 0x3F && deadByte1 != 0x01);

            if (!inMatch) {
                missedFrames++;
                if (missedFrames > 150) {
                    break;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }

            missedFrames = 0;

            if (ignoreKnocked && isKnock) {
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
                continue;
            }

            if (isAlive && !wasAlive) {
                std::lock_guard<std::mutex> lock(aliveMutex);
                playersAlive++;
                wasAlive = true;
            }
            else if (!isAlive && wasAlive) {
                std::lock_guard<std::mutex> lock(aliveMutex);
                playersAlive--;
                wasAlive = false;
            }

            std::vector<BYTE> currentHead(4), currentChest(4);
            if (!ReadProcessMemory(ProcessHandle, (LPCVOID)(headOffset), currentHead.data(), 4, NULL) ||
                !ReadProcessMemory(ProcessHandle, (LPCVOID)(chestOffset), currentChest.data(), 4, NULL)) {
                continue;
            }

            std::pair<std::vector<BYTE>, std::vector<BYTE>> saved;
            {
                std::lock_guard<std::mutex> lock(valueMutex);
                auto it = originalValues.find(base);
                if (it == originalValues.end()) continue;
                saved = it->second;
            }

            if (IsAimbotOn && aimbotRunning) {
                if (isAlive) {
                    if (!std::equal(currentHead.begin(), currentHead.end(), saved.second.begin())) {
                        WriteProcessMemory(ProcessHandle, (LPVOID)(headOffset), saved.second.data(), 4, NULL);
                        writeCount++;
                    }

                    if (!std::equal(currentChest.begin(), currentChest.end(), saved.first.begin())) {
                        WriteProcessMemory(ProcessHandle, (LPVOID)(chestOffset), saved.first.data(), 4, NULL);
                        writeCount++;
                    }
                }
                else if (isDead || isKnock) {
                    if (!std::equal(currentHead.begin(), currentHead.end(), saved.first.begin())) {
                        WriteProcessMemory(ProcessHandle, (LPVOID)(headOffset), saved.first.data(), 4, NULL);
                        writeCount++;
                    }

                    if (!std::equal(currentChest.begin(), currentChest.end(), saved.second.begin())) {
                        WriteProcessMemory(ProcessHandle, (LPVOID)(chestOffset), saved.second.data(), 4, NULL);
                        writeCount++;
                    }
                }
            }
            else {
                WriteProcessMemory(ProcessHandle, (LPVOID)(headOffset), saved.first.data(), 4, NULL);
                WriteProcessMemory(ProcessHandle, (LPVOID)(chestOffset), saved.second.data(), 4, NULL);
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }

        if (wasAlive) {
            std::lock_guard<std::mutex> lock(aliveMutex);
            playersAlive--;
        }
    }

    std::unordered_map<DWORD_PTR, std::array<float, 3>> originalHeadPositions;
    std::unordered_set<DWORD_PTR> replacedAddresses;
    void ResetAimbotState()
    {
        originalHeadPositions.clear();
        replacedAddresses.clear();
        aimbotRunning = false;
        isPlayerInMatch = false;
        playersAlive = 0;
        playersDead = 0;
    }

    const char* GetEmulatorRunning() {
        if (GetPid("HD-Player.exe") != 0)
            return "HD-Player.exe";
        else if (GetPid("HD-Player") != 0)
            return "HD-Player";
        else if (GetPid("MEmuHeadless.exe") != 0)
            return "MEmuHeadless.exe";
        else if (GetPid("LdVBoxHeadless.exe") != 0)
            return "LdVBoxHeadless.exe";
        else if (GetPid("AndroidProcess.exe") != 0)
            return "AndroidProcess.exe";
        else if (GetPid("Nox.exe") != 0)
            return "Nox.exe";
        return nullptr;
    }

    void ReWrite(std::string type, DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* Search, BYTE* Replace) {
        if (!this->AttackProcess(GetEmulatorRunning())) {
            MemoryLogs = "Panel : Failed to attach to process!";
            return;
        }

        bool Status = this->ReplacePattern(dwStartRange, dwEndRange, Search, Replace, true);
        MemoryLogs = Status ? "Panel : Pattern replaced successfully!" : "Panel : Failed to replace pattern!";
        CloseHandle(ProcessHandle);
        ProcessHandle = nullptr;
    }

    void deWrite(DWORD_PTR dwStartRange, DWORD_PTR dwEndRange, BYTE* Search, BYTE* Replace) {
        if (!this->AttackProcess(GetEmulatorRunning())) {
            MemoryLogs = "Panel : Failed to attach to process!";
            return;
        }
        this->ReplacePattern(dwStartRange, dwEndRange, Search, Replace, true);
        CloseHandle(ProcessHandle);
        ProcessHandle = nullptr;
    }

    typedef struct _MEMORY_REGION {
        DWORD_PTR dwBaseAddr;
        DWORD_PTR dwMemorySize;
    } MEMORY_REGION;

    // Fix _tcsicmp usage: convert procname to wchar_t*
    int GetPid(const char* procname) {
        if (procname == nullptr) return 0;
        DWORD pid = 0;
        DWORD threadCount = 0;

        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE) return 0;

        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(PROCESSENTRY32);
        if (Process32First(hSnap, &pe)) {
            do {
                // Convert procname to wchar_t*
                wchar_t wProcname[MAX_PATH];
                mbstowcs(wProcname, procname, MAX_PATH);
                if (wcscmp(pe.szExeFile, wProcname) == 0) {
                    if ((int)pe.cntThreads > threadCount) {
                        threadCount = pe.cntThreads;
                        pid = pe.th32ProcessID;
                    }
                }
            } while (Process32Next(hSnap, &pe));
        }
        CloseHandle(hSnap);
        return pid;
    }

    static int findMyProc(const char* procname) {
        if (procname == nullptr) return 0;
        DWORD pid = 0;
        DWORD threadCount = 0;

        HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnap == INVALID_HANDLE_VALUE) return 0;

        PROCESSENTRY32 pe;
        pe.dwSize = sizeof(PROCESSENTRY32);
        if (Process32First(hSnap, &pe)) {
            do {
                wchar_t wProcname[MAX_PATH];
                mbstowcs(wProcname, procname, MAX_PATH);
                if (wcscmp(pe.szExeFile, wProcname) == 0) {
                    if ((int)pe.cntThreads > threadCount) {
                        threadCount = pe.cntThreads;
                        pid = pe.th32ProcessID;
                    }
                }
            } while (Process32Next(hSnap, &pe));
        }
        CloseHandle(hSnap);
        return pid;
    }

    // Attach to process by name, set ProcessHandle and ProcessId
    bool AttackProcess(const char* procname) {
        if (!procname) return false;
        DWORD pid = GetPid(procname);
        if (pid == 0) return false;
        HANDLE hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        if (!hProc || hProc == INVALID_HANDLE_VALUE) return false;
        ProcessHandle = hProc;
        ProcessId = pid;
        return true;
    }

    // Scan process memory for a pattern, fill AddressScan with found addresses
    bool FindPattern(DWORD_PTR start, DWORD_PTR end, BYTE* pattern, std::vector<DWORD_PTR>& AddressScan) {
        SIZE_T regionSize = 4096; // Scan in 4KB chunks
        std::vector<BYTE> buffer(regionSize);
        SIZE_T bytesRead;
        for (DWORD_PTR addr = start; addr < end; addr += regionSize) {
            if (ReadProcessMemory(ProcessHandle, (LPCVOID)addr, buffer.data(), regionSize, &bytesRead)) {
                for (SIZE_T i = 0; i < bytesRead; ++i) {
                    bool match = true;
                    for (SIZE_T j = 0; j < 16; ++j) { // Only first 16 bytes for demo
                        if ((i + j) >= bytesRead) { match = false; break; }
                        if (pattern[j] != '?' && buffer[i + j] != pattern[j]) {
                            match = false;
                            break;
                        }
                    }
                    if (match) {
                        AddressScan.push_back(addr + i);
                    }
                }
            }
        }
        return !AddressScan.empty();
    }

    // Scan process memory for a pattern, fill AddressScan with found addresses (safe version)
    bool FindPatternSafe(BYTE* pattern, size_t patternSize, std::vector<DWORD_PTR>& AddressScan) {
        if (!ProcessHandle || ProcessHandle == INVALID_HANDLE_VALUE) {
            return false;
        }
        
        // Get system info to determine scan range
        SYSTEM_INFO si;
        GetSystemInfo(&si);
        
        DWORD_PTR startAddr = (DWORD_PTR)si.lpMinimumApplicationAddress;
        DWORD_PTR endAddr = (DWORD_PTR)si.lpMaximumApplicationAddress;
        SIZE_T scanSize = 64 * 1024; // 64KB chunks for better granularity
        int chunks_scanned = 0;
        int total_regions = 0;
        
        // First pass: count total regions
        DWORD_PTR addr = startAddr;
        while (addr < endAddr) {
            MEMORY_BASIC_INFORMATION mbi;
            if (VirtualQueryEx(ProcessHandle, (LPCVOID)addr, &mbi, sizeof(mbi)) == sizeof(mbi)) {
                if (mbi.State == MEM_COMMIT && 
                    (mbi.Protect & (PAGE_READWRITE | PAGE_READONLY | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))) {
                    total_regions++;
                }
                addr = (DWORD_PTR)mbi.BaseAddress + mbi.RegionSize;
            } else {
                addr += scanSize;
            }
        }
        
        // Second pass: scan each region
        addr = startAddr;
        int regions_scanned = 0;
        
        while (addr < endAddr && regions_scanned < total_regions) {
            MEMORY_BASIC_INFORMATION mbi;
            if (VirtualQueryEx(ProcessHandle, (LPCVOID)addr, &mbi, sizeof(mbi)) != sizeof(mbi)) {
                addr += scanSize;
                continue;
            }
            
            // Only scan committed, readable memory
            if (mbi.State == MEM_COMMIT && 
                (mbi.Protect & (PAGE_READWRITE | PAGE_READONLY | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE))) {
                
                regions_scanned++;
                
                // Scan this region in smaller chunks
                DWORD_PTR regionStart = (DWORD_PTR)mbi.BaseAddress;
                DWORD_PTR regionEnd = regionStart + mbi.RegionSize;
                
                for (DWORD_PTR chunkAddr = regionStart; chunkAddr < regionEnd; chunkAddr += scanSize) {
                    chunks_scanned++;
                    
                    SIZE_T chunkSize = min(scanSize, regionEnd - chunkAddr);
                    if (chunkSize < patternSize) continue;
                    
                    std::vector<BYTE> buffer(chunkSize);
                    SIZE_T bytesRead;
                    
                    if (ReadProcessMemory(ProcessHandle, (LPCVOID)chunkAddr, buffer.data(), chunkSize, &bytesRead)) {
                        for (SIZE_T i = 0; i <= bytesRead - patternSize; ++i) {
                            bool match = true;
                            for (SIZE_T j = 0; j < patternSize; ++j) {
                                if (pattern[j] != '?' && buffer[i + j] != pattern[j]) {
                                    match = false;
                                    break;
                                }
                            }
                            if (match) {
                                DWORD_PTR foundAddr = chunkAddr + i;
                                AddressScan.push_back(foundAddr);
                                
                                // Limit to first 20 matches
                                if (AddressScan.size() >= 20) {
                                    goto scan_complete;
                                }
                            }
                        }
                    }
                }
            }
            
            addr = (DWORD_PTR)mbi.BaseAddress + mbi.RegionSize;
        }
        
        scan_complete:
        return !AddressScan.empty();
    }

    // Replace pattern in process memory between start and end
    bool ReplacePattern(DWORD_PTR start, DWORD_PTR end, BYTE* search, BYTE* replace, bool firstOnly) {
        SIZE_T regionSize = 4096;
        std::vector<BYTE> buffer(regionSize);
        SIZE_T bytesRead;
        bool replaced = false;
        for (DWORD_PTR addr = start; addr < end; addr += regionSize) {
            if (ReadProcessMemory(ProcessHandle, (LPCVOID)addr, buffer.data(), regionSize, &bytesRead)) {
                for (SIZE_T i = 0; i < bytesRead; ++i) {
                    bool match = true;
                    for (SIZE_T j = 0; j < 16; ++j) {
                        if (search[j] != '?' && buffer[i + j] != search[j]) {
                            match = false;
                            break;
                        }
                    }
                    if (match) {
                        WriteProcessMemory(ProcessHandle, (LPVOID)(addr + i), replace, 16, NULL);
                        replaced = true;
                        if (firstOnly) return true;
                    }
                }
            }
        }
        return replaced;
    }

    void DisplayStatus() {
        system("cls");
        cout << "==================== AIMBOT CONSOLE ====================" << endl;
        cout << "Status: " << (IsAimbotOn ? "ACTIVE" : "INACTIVE") << endl;
        cout << "Process: " << (ProcessHandle ? "CONNECTED" : "DISCONNECTED") << endl;
        cout << "Players Alive: " << playersAlive << endl;
        cout << "Target Bone: ";
        switch (selectedBone) {
            case NECK: cout << "Neck"; break;
            case LEFT_NECK: cout << "Left Neck"; break;
            case RIGHT_NECK: cout << "Right Neck"; break;
            case LEFT_SHOULDER: cout << "Left Shoulder"; break;
            case RIGHT_SHOULDER: cout << "Right Shoulder"; break;
        }
        cout << endl;
        cout << "Ignore Knocked: " << (ignoreKnocked ? "YES" : "NO") << endl;
        cout << "Ignore Bots: " << (ignoreBots ? "YES" : "NO") << endl;
        cout << "=========================================================" << endl;
        cout << "Controls:" << endl;
        cout << "SPACE - Toggle Aimbot ON/OFF" << endl;
        cout << "1-5 - Change Target Bone" << endl;
        cout << "K - Toggle Ignore Knocked" << endl;
        cout << "B - Toggle Ignore Bots" << endl;
        cout << "R - Restart Aimbot" << endl;
        cout << "Q - Quit" << endl;
        cout << "=========================================================" << endl;
    }
};

// Global instance
tenzomem memory;

void ConsoleInputHandler() {
    while (true) {
        if (_kbhit()) {
            char key = _getch();
            switch (key) {
                case ' ': // Space - Toggle aimbot
                    memory.ToggleAimbot();
                    break;
                case '1': // Target Neck
                    memory.selectedBone = NECK;
                    cout << "Target changed to: Neck" << endl;
                    break;
                case '2': // Target Left Neck
                    memory.selectedBone = LEFT_NECK;
                    cout << "Target changed to: Left Neck" << endl;
                    break;
                case '3': // Target Right Neck
                    memory.selectedBone = RIGHT_NECK;
                    cout << "Target changed to: Right Neck" << endl;
                    break;
                case '4': // Target Left Shoulder
                    memory.selectedBone = LEFT_SHOULDER;
                    cout << "Target changed to: Left Shoulder" << endl;
                    break;
                case '5': // Target Right Shoulder
                    memory.selectedBone = RIGHT_SHOULDER;
                    cout << "Target changed to: Right Shoulder" << endl;
                    break;
                case 'k':
                case 'K': // Toggle ignore knocked
                    memory.ignoreKnocked = !memory.ignoreKnocked;
                    cout << "Ignore Knocked: " << (memory.ignoreKnocked ? "ON" : "OFF") << endl;
                    break;
                case 'b':
                case 'B': // Toggle ignore bots
                    memory.ignoreBots = !memory.ignoreBots;
                    cout << "Ignore Bots: " << (memory.ignoreBots ? "ON" : "OFF") << endl;
                    break;
                case 'r':
                case 'R': // Restart aimbot
                    cout << "Restarting aimbot..." << endl;
                    std::thread([]() {
                        memory.ExtAimbot();
                    }).detach();
                    break;
                case 'q':
                case 'Q': // Quit
                    cout << "Shutting down..." << endl;
                    memory.stopAllThreads = true;
                    memory.IsAimbotOn = false;
                    exit(0);
                    break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
}

int main() {
    cout << "Aimbot Console Application" << endl;
    cout << "Initializing..." << endl;
    
    // Auto-start aimbot
    cout << "Starting aimbot automatically..." << endl;
    std::thread aimbotThread([]() {
        memory.ExtAimbot();
    });
    aimbotThread.detach();
    
    // Start input handler thread
    std::thread inputThread(ConsoleInputHandler);
    inputThread.detach();
    
    // Main display loop
    while (true) {
        memory.DisplayStatus();
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
    
    return 0;
}