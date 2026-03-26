/*
================================================================================
Roblox IP Checker - Linux Version
Auto detect Roblox/Sober and get server IP
================================================================================
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <signal.h>
#include <time.h>
#include <ctype.h>

// ==================== STRUCTURES ====================
typedef struct {
    char window_title[256];
    char process_name[256];
    int process_id;
    char server_ip[32];
    int server_port;
} RobloxInfo;

// ==================== FUNCTION DECLARATIONS ====================
void GetRobloxProcesses(RobloxInfo* infos, int* count);
void GetProcessName(int pid, char* name, int size);
void GetWindowTitle(int pid, char* title, int size);
void GetRobloxServerIP(int pid, char* ip, int* port);
void GetNetworkConnections(int pid, char* ip, int* port);
void SaveToFile(RobloxInfo* infos, int count);
void PrintInfo(RobloxInfo* info);
int IsRobloxProcess(const char* name);

// ==================== MAIN ====================
int main() {
    printf("[+] Roblox IP Checker Started (Linux Version)\n");
    printf("[+] Scanning for Roblox/Sober processes...\n");
    
    RobloxInfo found_windows[10];
    int process_count = 0;
    
    GetRobloxProcesses(found_windows, &process_count);
    
    if (process_count == 0) {
        printf("[-] No Roblox/Sober processes found\n");
        
        // Create file with "not found" status
        FILE* f = fopen("roblox_ip.txt", "w");
        if (f) {
            time_t now;
            time(&now);
            fprintf(f, "STATUS: NOT_FOUND\n");
            fprintf(f, "TIME: %s", ctime(&now));
            fprintf(f, "MESSAGE: Roblox/Sober is not running\n");
            fclose(f);
            printf("[+] Created roblox_ip.txt (Not Found)\n");
        }
        
        // Also try to find if Sober is running via pgrep
        printf("\n[*] Checking for Sober...\n");
        system("pgrep -l sober 2>/dev/null || echo 'Sober not found'");
        
        return 0;
    }
    
    printf("\n[+] Found %d Roblox/Sober process(es)\n", process_count);
    
    // Save all found processes
    SaveToFile(found_windows, process_count);
    
    for (int i = 0; i < process_count; i++) {
        PrintInfo(&found_windows[i]);
    }
    
    printf("\n[+] Done! Check roblox_ip.txt for results\n");
    
    // Auto open file with default editor
    system("xdg-open roblox_ip.txt 2>/dev/null || cat roblox_ip.txt");
    
    return 0;
}

// ==================== GET ROXBLOX PROCESSES ====================
void GetRobloxProcesses(RobloxInfo* infos, int* count) {
    DIR* dir;
    struct dirent* entry;
    *count = 0;
    
    // Open /proc directory
    dir = opendir("/proc");
    if (!dir) {
        printf("[-] Cannot open /proc directory\n");
        return;
    }
    
    while ((entry = readdir(dir)) != NULL && *count < 10) {
        // Check if entry is a number (PID)
        int is_pid = 1;
        for (int i = 0; entry->d_name[i]; i++) {
            if (!isdigit(entry->d_name[i])) {
                is_pid = 0;
                break;
            }
        }
        
        if (!is_pid) continue;
        
        int pid = atoi(entry->d_name);
        
        // Get process name
        char proc_name[256] = {0};
        GetProcessName(pid, proc_name, sizeof(proc_name));
        
        if (IsRobloxProcess(proc_name)) {
            infos[*count].process_id = pid;
            strcpy(infos[*count].process_name, proc_name);
            GetWindowTitle(pid, infos[*count].window_title, sizeof(infos[*count].window_title));
            GetRobloxServerIP(pid, infos[*count].server_ip, &infos[*count].server_port);
            (*count)++;
        }
    }
    
    closedir(dir);
}

// ==================== CHECK IF PROCESS IS ROXBLOX ====================
int IsRobloxProcess(const char* name) {
    const char* roblox_names[] = {
        "RobloxPlayerBeta",
        "RobloxStudioBeta",
        "RobloxPlayer",
        "Roblox",
        "sober",
        "RobloxApp",
        "RobloxGameClient",
        NULL
    };
    
    // Convert to lowercase for comparison
    char lower_name[256];
    strcpy(lower_name, name);
    for (int i = 0; lower_name[i]; i++) {
        lower_name[i] = tolower(lower_name[i]);
    }
    
    for (int i = 0; roblox_names[i] != NULL; i++) {
        char lower_check[256];
        strcpy(lower_check, roblox_names[i]);
        for (int j = 0; lower_check[j]; j++) {
            lower_check[j] = tolower(lower_check[j]);
        }
        
        if (strstr(lower_name, lower_check) != NULL) {
            return 1;
        }
    }
    
    return 0;
}

// ==================== GET PROCESS NAME FROM PID ====================
void GetProcessName(int pid, char* name, int size) {
    char path[256];
    char line[256];
    FILE* f;
    
    snprintf(path, sizeof(path), "/proc/%d/comm", pid);
    f = fopen(path, "r");
    if (f) {
        if (fgets(line, sizeof(line), f)) {
            // Remove newline
            line[strcspn(line, "\n")] = 0;
            strncpy(name, line, size - 1);
            name[size - 1] = '\0';
        }
        fclose(f);
    } else {
        strcpy(name, "Unknown");
    }
}

// ==================== GET WINDOW TITLE FROM PID ====================
void GetWindowTitle(int pid, char* title, int size) {
    char path[256];
    char line[1024];
    FILE* f;
    int found = 0;
    
    // Try to get window title from /proc/pid/environ (for X11)
    snprintf(path, sizeof(path), "/proc/%d/environ", pid);
    f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof(line), f)) {
            if (strstr(line, "DISPLAY=") || strstr(line, "XAUTHORITY=")) {
                // Try to use xdotool to get window title
                char cmd[512];
                snprintf(cmd, sizeof(cmd), "xdotool search --pid %d 2>/dev/null | head -1 | xargs xdotool getwindowname 2>/dev/null", pid);
                FILE* pipe = popen(cmd, "r");
                if (pipe) {
                    if (fgets(title, size, pipe)) {
                        title[strcspn(title, "\n")] = 0;
                        found = 1;
                    }
                    pclose(pipe);
                }
                break;
            }
        }
        fclose(f);
    }
    
    if (!found) {
        // Alternative: check command line for window title
        snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
        f = fopen(path, "r");
        if (f) {
            if (fgets(line, sizeof(line), f)) {
                // Replace null bytes with spaces
                for (int i = 0; i < sizeof(line) - 1 && line[i]; i++) {
                    if (line[i] == 0) line[i] = ' ';
                }
                strncpy(title, line, size - 1);
                title[size - 1] = '\0';
            }
            fclose(f);
        } else {
            strcpy(title, "No window");
        }
    }
}

// ==================== GET ROXBLOX SERVER IP ====================
void GetRobloxServerIP(int pid, char* ip, int* port) {
    strcpy(ip, "Unknown");
    *port = 0;
    
    // First try to get from command line
    char cmdline[2048] = {0};
    char path[256];
    FILE* f;
    
    snprintf(path, sizeof(path), "/proc/%d/cmdline", pid);
    f = fopen(path, "r");
    if (f) {
        if (fgets(cmdline, sizeof(cmdline), f)) {
            // Replace null bytes with spaces
            for (int i = 0; i < sizeof(cmdline) - 1 && cmdline[i]; i++) {
                if (cmdline[i] == 0) cmdline[i] = ' ';
            }
            
            // Look for IP pattern
            char* http = strstr(cmdline, "http://");
            if (http) {
                char* start = http + 7;
                char* colon = strchr(start, ':');
                if (colon) {
                    int len = colon - start;
                    if (len > 0 && len < 32) {
                        strncpy(ip, start, len);
                        ip[len] = '\0';
                        *port = atoi(colon + 1);
                        fclose(f);
                        return;
                    }
                }
            }
            
            // Look for IP:port pattern
            char* ip_start = strstr(cmdline, "\\x");
            if (!ip_start) ip_start = strstr(cmdline, "://");
            if (ip_start) ip_start += 3;
            else ip_start = cmdline;
            
            // Find IP pattern (xxx.xxx.xxx.xxx)
            char* ptr = ip_start;
            while (*ptr) {
                if (isdigit(*ptr) && strchr(ptr, '.')) {
                    char* ip_end = ptr;
                    int dots = 0;
                    while (*ip_end && (isdigit(*ip_end) || *ip_end == '.')) {
                        if (*ip_end == '.') dots++;
                        ip_end++;
                    }
                    if (dots == 3) {
                        int len = ip_end - ptr;
                        if (len > 0 && len < 32) {
                            strncpy(ip, ptr, len);
                            ip[len] = '\0';
                            
                            // Look for port after IP
                            char* port_ptr = ip_end;
                            if (*port_ptr == ':') {
                                *port = atoi(port_ptr + 1);
                            }
                            fclose(f);
                            return;
                        }
                    }
                }
                ptr++;
            }
        }
        fclose(f);
    }
    
    // Get from network connections
    GetNetworkConnections(pid, ip, port);
}

// ==================== GET NETWORK CONNECTIONS ====================
void GetNetworkConnections(int pid, char* ip, int* port) {
    FILE* f;
    char line[512];
    char path[256];
    
    snprintf(path, sizeof(path), "/proc/%d/net/tcp", pid);
    f = fopen(path, "r");
    if (!f) {
        snprintf(path, sizeof(path), "/proc/%d/net/tcp6", pid);
        f = fopen(path, "r");
    }
    
    if (f) {
        // Skip header line
        fgets(line, sizeof(line), f);
        
        while (fgets(line, sizeof(line), f)) {
            char local_addr[64], remote_addr[64];
            int local_port, remote_port, state;
            
            // Parse /proc/net/tcp line
            // Format: sl  local_address rem_address   st tx_queue rx_queue tr tm->when retrnsmt   uid  timeout inode
            sscanf(line, "%*d: %64[0-9A-Fa-f]:%x %64[0-9A-Fa-f]:%x %x", 
                   local_addr, &local_port, remote_addr, &remote_port, &state);
            
            // Check if connection is established (state 01 = ESTABLISHED)
            if (state == 1 || state == 0x01) {
                // Convert hex IP to dotted decimal
                unsigned int ip_hex;
                sscanf(remote_addr, "%x", &ip_hex);
                
                // Convert from network byte order
                struct in_addr addr;
                addr.s_addr = htonl(ip_hex);
                char* ip_str = inet_ntoa(addr);
                
                if (ip_str && strcmp(ip_str, "0.0.0.0") != 0 && 
                    strcmp(ip_str, "127.0.0.1") != 0 &&
                    strcmp(ip_str, "255.255.255.255") != 0) {
                    strcpy(ip, ip_str);
                    *port = remote_port;
                    fclose(f);
                    return;
                }
            }
        }
        fclose(f);
    }
    
    // Alternative: use netstat
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "netstat -tnp 2>/dev/null | grep %d | grep ESTABLISHED | head -1", pid);
    FILE* pipe = popen(cmd, "r");
    if (pipe) {
        if (fgets(line, sizeof(line), pipe)) {
            // Parse netstat output
            // Format: tcp  0  0 127.0.0.1:1234 1.2.3.4:5678 ESTABLISHED 12345/process
            char* token = strtok(line, " ");
            while (token) {
                if (strchr(token, ':') && strchr(token, '.')) {
                    // Found IP:port pattern
                    char* colon = strchr(token, ':');
                    if (colon) {
                        *colon = '\0';
                        strcpy(ip, token);
                        *port = atoi(colon + 1);
                        pclose(pipe);
                        return;
                    }
                }
                token = strtok(NULL, " ");
            }
        }
        pclose(pipe);
    }
}

// ==================== SAVE TO FILE ====================
void SaveToFile(RobloxInfo* infos, int count) {
    FILE* f = fopen("roblox_ip.txt", "w");
    if (!f) return;
    
    time_t now;
    time(&now);
    struct tm* tm_info = localtime(&now);
    char time_str[64];
    strftime(time_str, sizeof(time_str), "%Y-%m-%d %H:%M:%S", tm_info);
    
    fprintf(f, "========================================\n");
    fprintf(f, "ROBLOX SERVER IP DETECTOR (Linux)\n");
    fprintf(f, "========================================\n\n");
    fprintf(f, "TIME: %s\n", time_str);
    fprintf(f, "PROCESSES FOUND: %d\n\n", count);
    
    for (int i = 0; i < count; i++) {
        fprintf(f, "--- PROCESS %d ---\n", i + 1);
        fprintf(f, "PROCESS NAME: %s\n", infos[i].process_name);
        fprintf(f, "PROCESS ID: %d\n", infos[i].process_id);
        fprintf(f, "WINDOW TITLE: %s\n", infos[i].window_title);
        fprintf(f, "SERVER IP: %s\n", infos[i].server_ip);
        fprintf(f, "SERVER PORT: %d\n\n", infos[i].server_port);
        
        if (strcmp(infos[i].server_ip, "Unknown") != 0) {
            fprintf(f, "CONNECT COMMANDS:\n");
            fprintf(f, "  connect %s:%d\n", infos[i].server_ip, infos[i].server_port);
            fprintf(f, "  nc -v %s %d\n", infos[i].server_ip, infos[i].server_port);
            fprintf(f, "  telnet %s %d\n\n", infos[i].server_ip, infos[i].server_port);
        }
    }
    
    fprintf(f, "========================================\n");
    fprintf(f, "NOTE: For Sober, check ~/.sober/ for game logs\n");
    fprintf(f, "========================================\n");
    
    fclose(f);
}

// ==================== PRINT INFO TO CONSOLE ====================
void PrintInfo(RobloxInfo* info) {
    printf("\n========================================\n");
    printf("ROBLOX/SOBER DETECTED!\n");
    printf("========================================\n");
    printf("Process: %s (PID: %d)\n", info->process_name, info->process_id);
    printf("Window: %s\n", info->window_title);
    printf("Server IP: %s\n", info->server_ip);
    printf("Server Port: %d\n", info->server_port);
    printf("========================================\n");
}