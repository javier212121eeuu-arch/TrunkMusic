// PluginCrasheo v1.0.0 - anota que libreria estaba involucrada en un cierre.
#include <mod/amlmod.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <ctime>
#include <csignal>
#include <fcntl.h>
#include <pthread.h>
#include <unistd.h>
#include <ucontext.h>
#include <sys/uio.h>
#include <sys/syscall.h>

MYMOD(net.javi.plugincrasheo, PluginCrasheo, 1.0.0, Javi)

#define LOG_PATH "/storage/emulated/0/Android_unprotected/data/com.rockstargames.gtasa/PluginCrasheo.log"

// Sacado de TU registro de crash (solo sirve para tu libGTASA 2.10).
static const uintptr_t kCasilla = 0x8492C0;

static const int kSignals[] = { SIGSEGV, SIGABRT, SIGBUS, SIGILL, SIGFPE };
static struct sigaction g_old[5];

static void Write(const char* s)
{
    int fd = open(LOG_PATH, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (fd < 0) return;
    write(fd, s, strlen(s));
    close(fd);
}

// Lee memoria sin provocar otro crash si la direccion es mala.
static bool SafeRead(uintptr_t addr, void* out, size_t n)
{
    iovec local = { out, n };
    iovec remote = { (void*)addr, n };
    return syscall(__NR_process_vm_readv, getpid(), &local, 1, &remote, 1, 0) == (long)n;
}

struct Info { char name[128]; uintptr_t offset; bool exec; bool isMod; };

static bool IsMod(const char* path, const char* name)
{
    if (!strstr(name, ".so")) return false;
    if (!strncmp(path, "/system", 7) || !strncmp(path, "/apex", 5) ||
        !strncmp(path, "/vendor", 7) || !strncmp(path, "/product", 8)) return false;
    return !strstr(name, "libGTASA") && !strstr(name, "libc++") &&
           !strstr(name, "libAML") && !strstr(name, "PluginCrasheo");
}

// Busca a que libreria pertenece una direccion (lee /proc/self/maps).
static bool Find(uintptr_t addr, Info& out)
{
    int fd = open("/proc/self/maps", O_RDONLY);
    if (fd < 0) return false;
    char buf[1024], line[512];
    size_t len = 0;
    ssize_t n;
    char baseName[128] = "";
    uintptr_t base = 0;
    bool found = false;
    while (!found && (n = read(fd, buf, sizeof(buf))) > 0)
    {
        for (ssize_t i = 0; i < n && !found; i++)
        {
            if (buf[i] != '\n')
            {
                if (len < sizeof(line) - 1) line[len++] = buf[i];
                continue;
            }
            line[len] = 0;
            len = 0;
            char* p = nullptr;
            uintptr_t a = strtoull(line, &p, 16);
            uintptr_t b = strtoull(p + 1, &p, 16);
            bool exec = p[3] == 'x';
            const char* path = strchr(line, '/');
            const char* name = path ? strrchr(path, '/') + 1 : "(memoria sin nombre)";
            if (path && strcmp(name, baseName))
            {
                snprintf(baseName, sizeof(baseName), "%s", name);
                base = a;
            }
            if (addr >= a && addr < b)
            {
                snprintf(out.name, sizeof(out.name), "%s", name);
                out.offset = path ? addr - base : addr - a;
                out.exec = exec;
                out.isMod = path && IsMod(path, name);
                found = true;
            }
        }
    }
    close(fd);
    return found;
}

static void Report(const char* label, uintptr_t addr, char* culprit)
{
    addr &= 0x00FFFFFFFFFFFFFFULL;
    Info in;
    char line[320];
    if (!Find(addr, in))
        snprintf(line, sizeof(line), "  %s 0x%llx -> direccion basura\n", label, (unsigned long long)addr);
    else
    {
        snprintf(line, sizeof(line), "  %s %s + 0x%llx%s\n", label, in.name,
                 (unsigned long long)in.offset, in.isMod ? "  <-- MOD" : "");
        if (in.isMod && !culprit[0]) snprintf(culprit, 128, "%s", in.name);
    }
    Write(line);
}

static void Handler(int sig, siginfo_t* si, void* ctx)
{
    static volatile sig_atomic_t busy = 0;
    int idx = 0;
    while (idx < 4 && kSignals[idx] != sig) idx++;

    if (!busy)
    {
        busy = 1;
        ucontext_t* uc = (ucontext_t*)ctx;
        char culprit[128] = "";
        char line[320];
        snprintf(line, sizeof(line), "\n===== CRASH senal %d, direccion %p, hora %lld =====\n",
                 sig, si->si_addr, (long long)time(nullptr));
        Write(line);
        Report("Se rompio en:", uc->uc_mcontext.pc, culprit);
        Report("Llamado desde:", uc->uc_mcontext.regs[30], culprit);

        Write(" Cadena de llamadas:\n");
        uintptr_t fp = uc->uc_mcontext.regs[29];
        for (int i = 0; i < 24 && fp; i++)
        {
            uintptr_t pair[2];
            if (!SafeRead(fp, pair, sizeof(pair))) break;
            Report("  ", pair[1], culprit);
            if (pair[0] <= fp) break;
            fp = pair[0];
        }

        if (culprit[0])
            snprintf(line, sizeof(line), "SOSPECHOSO PRINCIPAL: %s (es una pista, no una prueba)\n", culprit);
        else
            snprintf(line, sizeof(line), "SIN SOSPECHOSO: ningun mod aparece en las llamadas.\n");
        Write(line);
    }

    struct sigaction& old = g_old[idx];
    if ((old.sa_flags & SA_SIGINFO) && old.sa_sigaction)
        old.sa_sigaction(sig, si, ctx);
    else if (old.sa_handler != SIG_DFL && old.sa_handler != SIG_IGN)
        old.sa_handler(sig);
    else
    {
        signal(sig, SIG_DFL);
        raise(sig);
    }
}

static void* Watch(void* arg)
{
    uintptr_t slot = (uintptr_t)arg, last = 0;
    for (;;)
    {
        uintptr_t v = 0;
        if (SafeRead(slot, &v, sizeof(v)) && v != last)
        {
            Info in;
            char line[320];
            bool ok = Find(v & 0x00FFFFFFFFFFFFFFULL, in) && in.exec;
            snprintf(line, sizeof(line), "CASILLA hora %lld: ahora 0x%llx -> %s%s\n",
                     (long long)time(nullptr), (unsigned long long)v,
                     ok ? in.name : "BASURA", (ok && in.isMod) ? "  <-- MOD" : "");
            Write(line);
            last = v;
        }
        usleep(100000);
    }
    return nullptr;
}

ON_MOD_LOAD()
{
    Write("\n--- PluginCrasheo 1.0.0 cargado ---\n");

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = Handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (int i = 0; i < 5; i++) sigaction(kSignals[i], &sa, &g_old[i]);

    uintptr_t game = aml->GetLib("libGTASA.so");
    if (game)
    {
        pthread_t t;
        if (pthread_create(&t, nullptr, Watch, (void*)(game + kCasilla)) == 0)
            pthread_detach(t);
    }
}
