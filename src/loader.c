/* Loads the Android (armeabi, soft-float) game library. Built static + soft-float so ABIs match. */
#define _GNU_SOURCE
#include <elf.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/mman.h>
#include "shims.h"
extern uintptr_t lib_base, lib_span, lib_exidx; extern int lib_nexidx;
static Elf32_Sym *g_sym; static const char *g_str; static int g_nsym;
void *lib_symbol(const char *name) {
    for (int i = 1; i < g_nsym; i++)
        if (g_sym[i].st_shndx != SHN_UNDEF && !strcmp(g_str + g_sym[i].st_name, name)) return (void *)(lib_base + g_sym[i].st_value);
    return 0;
}

void lib_list(const char *prefix) {
    for (int i = 1; i < g_nsym; i++)
        if (g_sym[i].st_shndx != SHN_UNDEF && !strncmp(g_str + g_sym[i].st_name, prefix, strlen(prefix))) printf("export %s\n", g_str + g_sym[i].st_name);
}
static int missing(const char *n) {
    static const char *seen[512]; static int c;
    for (int i = 0; i < c; i++) if (seen[i] == n) return 0;
    if (c < 512) seen[c++] = n;
    printf("CALLED STUB: %s\n", n);
    return 0;
}
static uintptr_t stub(const char *name) {
    static uint32_t *pool; static int used;
    if (!pool) pool = mmap(0, 1 << 16, PROT_READ|PROT_WRITE|PROT_EXEC, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if (used + 4 > (1 << 14)) { puts("stub pool full"); exit(1); }
    uint32_t *s = pool + used; used += 4;
    s[0] = 0xe59f0000; /* ldr r0,[pc] */  s[1] = 0xe59ff000; /* ldr pc,[pc] */
    s[2] = (uintptr_t)name; s[3] = (uintptr_t)missing;
    __builtin___clear_cache((char *)s, (char *)(s + 4));
    return (uintptr_t)s;
}

int main(int argc, char **argv) {
    setvbuf(stdout, 0, _IONBF, 0);
    if (argc < 2) { puts("usage: aos2 lib.so [--init] [--boot game.apk]"); return 1; }
    int init = 0; const char *apk = 0;
    for (int i = 2; i < argc; i++) { init |= !strcmp(argv[i], "--init");
        if (!strcmp(argv[i], "--boot") && i + 1 < argc) { apk = argv[++i]; init = 1; } }
    crash_handler();

    FILE *f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f);
    uint8_t *file = malloc(n); if (fread(file, 1, n, f) != (size_t)n) return 1; fclose(f);
    Elf32_Ehdr *eh = (void *)file;
    if (memcmp(eh->e_ident, ELFMAG, 4) || eh->e_machine != EM_ARM) { puts("not an ARM ELF"); return 1; }
    Elf32_Phdr *ph = (void *)(file + eh->e_phoff);
    size_t span = 0; Elf32_Dyn *dyn = 0;
    for (int i = 0; i < eh->e_phnum; i++)
        if (ph[i].p_type == PT_LOAD && ph[i].p_vaddr + ph[i].p_memsz > span) span = ph[i].p_vaddr + ph[i].p_memsz;
    uint8_t *base = mmap(0, span, PROT_READ|PROT_WRITE|PROT_EXEC, MAP_PRIVATE|MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED) { perror("mmap"); return 1; }
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD) memcpy(base + ph[i].p_vaddr, file + ph[i].p_offset, ph[i].p_filesz);
        if (ph[i].p_type == PT_DYNAMIC) dyn = (void *)(base + ph[i].p_vaddr);
    }
    Elf32_Sym *sym = 0; const char *str = 0; Elf32_Rel *rel = 0, *plt = 0;
    size_t nrel = 0, nplt = 0, ninit = 0; void (**ia)(void) = 0;
    for (; dyn->d_tag; dyn++) {
        void *p = base + dyn->d_un.d_ptr;
        switch (dyn->d_tag) {
        case DT_SYMTAB: sym = p; break;       case DT_STRTAB: str = p; break;
        case DT_REL: rel = p; break;          case DT_RELSZ: nrel = dyn->d_un.d_val / 8; break;
        case DT_JMPREL: plt = p; break;       case DT_PLTRELSZ: nplt = dyn->d_un.d_val / 8; break;
        case DT_INIT_ARRAY: ia = p; break;    case DT_INIT_ARRAYSZ: ninit = dyn->d_un.d_val / 4; break;
        }
    }
    lib_base = (uintptr_t)base; lib_span = span; g_sym = sym; g_str = str;
    for (int i = 0; i < eh->e_phnum; i++)
        if (ph[i].p_type == PT_ARM_EXIDX) { lib_exidx = lib_base + ph[i].p_vaddr; lib_nexidx = ph[i].p_memsz / 8; }
    for (; (uint8_t *)&sym[g_nsym] < (uint8_t *)str; g_nsym++) {}
    int unresolved = 0;
    for (size_t i = 0; i < nrel + nplt; i++) {
        Elf32_Rel *r = i < nrel ? &rel[i] : &plt[i - nrel];
        uint32_t *where = (void *)(base + r->r_offset);
        int type = ELF32_R_TYPE(r->r_info), idx = ELF32_R_SYM(r->r_info);
        uintptr_t v = 0;
        if (type == R_ARM_RELATIVE) { *where += (uintptr_t)base; continue; }
        if (type == R_ARM_NONE) continue;
        if (type != R_ARM_ABS32 && type != R_ARM_GLOB_DAT && type != R_ARM_JUMP_SLOT) { printf("unknown reloc %d\n", type); return 1; }
        if (sym[idx].st_shndx != SHN_UNDEF) v = (uintptr_t)base + sym[idx].st_value;
        else {
            const char *name = str + sym[idx].st_name;
            v = lookup_compat(name);
            if (!v) v = lookup_gl(name);
            if (!v) v = lookup_shim(name);
            if (!v && ELF32_ST_BIND(sym[idx].st_info) != STB_WEAK) {
                v = stub(name); unresolved++; printf("unresolved: %s\n", name);
            }
        }
        *where = type == R_ARM_ABS32 ? *where + v : v;
    }
    __builtin___clear_cache((char *)base, (char *)base + span);
    printf("loaded at %p, %d unresolved relocations, %zu constructors\n", (void *)base, unresolved, ninit);
    if (init) {
        for (size_t i = 0; i < ninit; i++)
            if (ia[i] && (intptr_t)ia[i] != -1) { ia[i](); }
        puts("constructors finished OK");
    }
    if (apk) boot(apk, 120);
    return 0;
}
