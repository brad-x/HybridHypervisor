// Standalone --kernel image: the same code frames run at many addresses, as Linux maps a program's pages at random ones. Everything that depends on the
// address has to come out right at each: rip-relative operands, return addresses, x87's last instruction, faults, and links inside and between pages.
#define kmain moving_code_unused_base_kmain
#include "kernel.c"
#undef kmain

// rdi: where the first page is mapped. rsi: whether to end in a fault. Exits with 0, or with the number of the check that failed.
__asm__(".text\n.p2align 12, 0xcc\n.globl _mc_blob\n_mc_blob:\nLmc:\n"
        "movq %rdi, %r15\n movq %rsi, %r13\n movl $1, %ebx\n"
        "leaq Lmc(%rip), %rax\n cmpq %r15, %rax\n jne Lbad\n"
        "incl %ebx\n callq 1f\n1: popq %rax\n leaq (1b - Lmc)(%r15), %rcx\n cmpq %rcx, %rax\n jne Lbad\n" // 2: a pushed return address
        "incl %ebx\n stc\n leaq 0x12345678(%rip), %rax\n2: jnc Lbad\n leaq (2b - Lmc + 0x12345678)(%r15), %rcx\n cmpq %rcx, %rax\n jne Lbad\n" // 3: far, flags kept
        "incl %ebx\n leaq -0x23456789(%rip), %rax\n3: leaq (3b - Lmc - 0x23456789)(%r15), %rcx\n cmpq %rcx, %rax\n jne Lbad\n"
        "incl %ebx\n cmpl $0x600DF00D, Ldata(%rip)\n jne Lbad\n" // 5: data on this page, then on the next
        "incl %ebx\n movl Ldata2(%rip), %eax\n cmpl $0x5EC07D, %eax\n jne Lbad\n"
        "incl %ebx\n leaq Lcallee(%rip), %rax\n leaq (4f - Lmc)(%r15), %rcx\n callq *%rax\n4: testl %eax, %eax\n jne Lbad\n" // 7: an indirect call
        "incl %ebx\n leaq (5f - Lmc)(%r15), %rcx\n callq Lcallee2\n5: testl %eax, %eax\n jne Lbad\n" // 8: a direct one to the next page
        "incl %ebx\n movl $100, %edx\n6: leaq Lmc(%rip), %rax\n subq %r15, %rax\n jne Lbad\n decl %edx\n jne 6b\n" // 9: a loop
        "incl %ebx\n fninit\n7: fld1\n fnstenv -64(%rsp)\n movl -52(%rsp), %eax\n leaq (7b - Lmc)(%r15), %rcx\n cmpl %ecx, %eax\n jne Lbad\n fninit\n"
        "incl %ebx\n jmp Lsecond\n"
        "Lbad: movl %ebx, %edi\nLexit: movl $1, %eax\n syscall\n ud2\n"
        "Lcallee: xorl %eax, %eax\n cmpq %rcx, (%rsp)\n setne %al\n retq\n"
        ".p2align 2\nLdata: .long 0x600DF00D\n"
        ".globl _mc_fault\n_mc_fault: movl (%r14), %eax\n ud2\n"
        ".p2align 12, 0xcc\n" // page 1
        "Lcallee2: xorl %eax, %eax\n cmpq %rcx, (%rsp)\n setne %al\n retq\n"
        "Ldata2: .long 0x5EC07D\n"
        "Lsecond: leaq Lsecond(%rip), %rax\n leaq (Lsecond - Lmc)(%r15), %rcx\n cmpq %rcx, %rax\n jne Lbad\n"
        "incl %ebx\n jmp Ltail\n"
        ".p2align 12, 0xcc\n .space 0xfe0, 0xcc\n" // page 2: a call that is the last thing on it, so that it returns to page 3
        "Ltail: leaq (Lafter - Lmc)(%r15), %rcx\n .space 0x1b - 7, 0x90\n .byte 0xe8\n .long Lcallee2 - Lafter\n"
        "Lafter: testl %eax, %eax\n jne Lbad\n leaq Lafter(%rip), %rax\n cmpq %rcx, %rax\n jne Lbad\n"
        "incl %ebx\n xorl %r12d, %r12d\n jmp Lchain\n"
        ".p2align 12, 0xcc\n" // page 4, mapped four times in a row: each jumps to the next, and has to know which it is
        "Lchain: leaq Lchain(%rip), %rax\n addq %rax, %r12\n cmpl $1000, %ebx\n je Lchain + 0x1000\n nop\n jmp Lchain + 0x1000\n"
        ".p2align 12, 0xcc\n" // the page after those
        "Lend: leaq (4 * 0x4000 + 0x6000)(,%r15,4), %rax\n cmpq %rax, %r12\n jne 8f\n"
        "incl %ebx\n leaq Lend(%rip), %rax\n leaq 0x8000(%r15), %rcx\n cmpq %rcx, %rax\n jne 8f\n"
        "testq %r13, %r13\n jne 9f\n xorl %ebx, %ebx\n"
        "8: movl %ebx, %edi\n movl $1, %eax\n syscall\n ud2\n"
        "9: xorl %r14d, %r14d\n leaq (_mc_fault_offset)(%r15), %rax\n jmpq *%rax\n"
        ".p2align 12, 0xcc\n.globl _mc_end\n_mc_end:\n"
        ".set _mc_fault_offset, _mc_fault - Lmc\n");
extern char mc_blob[], mc_fault[], mc_end[];

#define PAGES 9 // as mapped: 0 1 2 3 4 4 4 4 5
static const u8 page_of[PAGES] = {0, 1, 2, 3, 4, 4, 4, 4, 5};
#define SPACES 300

static u64 execute(u64 root, u64 va, u64 a0, u64 a1) {
    extern u64 enter_user_args(u64, u64, u64, u64, u64, u64);
    switch_to(root, 0, false);
    user_exit_status = ~0ULL;
    enter_user_args(va, USTACK_TOP - 64, 2, a0, a1, 0);
    return user_exit_status;
}

static void map_program(u64 root, u64 base, const u64 *frames) {
    for (u32 i = 0; i < PAGES; i++)
        map4k(root, base + i * 4096, frames[page_of[i]], P | U);
}

static void exit_code(u64 frame, u32 value) {
    // mov imm32,edi; mov $1,eax; syscall; ud2
    u8 *bytes = (u8 *)phys(frame);
    bytes[0] = 0xBF;
    for (u32 i = 0; i < 4; i++) bytes[1 + i] = (u8)(value >> (i * 8));
    bytes[5] = 0xB8; bytes[6] = 1; bytes[7] = bytes[8] = bytes[9] = 0;
    bytes[10] = 0x0F; bytes[11] = 0x05; bytes[12] = 0x0F; bytes[13] = 0x0B;
}

static void run_program(u64 root, u64 base, u64 n) {
    u64 r = execute(root, base, base, 0);
    CHECK(r == 0, "space %d at %x: check %d failed", n, base, r);
    r = execute(root, base, base, 1);
    CHECK(r == 0x10E && last_rip == base + (u64)(mc_fault - mc_blob) && last_cr2 == 0, "space %d at %x: status %x, fault at %x", n, base, r, last_rip);
}

void kmain(u64 ram) {
    ram_size = ram; next_frame = 32ULL << 20;
    setup_tables();
    memcpy(kernel_pml4, phys(read_cr3() & ADDR), 4096);
    fault_mode = M_EXIT_ON_FAULT;
    wrmsr(0xC0000080, rdmsr(0xC0000080) | 1 << 11); // the stacks are mapped NX
    CHECK(mc_end - mc_blob == 6 * 4096, "the program has %d bytes", (u64)(mc_end - mc_blob));
    u64 frames[6];
    for (u32 i = 0; i < 6; i++) {
        frames[i] = frame_alloc();
        memcpy(phys(frames[i]), mc_blob + i * 4096, 4096);
    }
    for (u64 n = 0; n < SPACES; n++) {
        u64 root = new_space(), page = n * 0x9E3779B97F4A7C15ULL >> 38; // 26 bits
        u64 base = n % 3 == 0 ? 0x7F0000000000ULL + page * 4096 : n % 3 == 1 ? 0x550000000000ULL + page * 4096 : 0x20000000ULL + (page & 0xFFFF) * 4096;
        map_program(root, base, frames);
        run_program(root, base, n);
        map_program(root, base + PAGES * 4096, frames); // again in the same space, next to it
        run_program(root, base + PAGES * 4096, n);
        run_program(root, base, n);
    }

    // One address, two frames in turn. Both frames are known at other addresses first.
    u64 one = frame_alloc(), two = frame_alloc(), root = new_space(), at = 0x7F1234567000ULL;
    exit_code(one, 5);
    exit_code(two, 6);
    for (u64 i = 1; i < 4; i++) {
        map4k(root, at + i * 0x100000, one, P | U);
        map4k(root, at + i * 0x200000 + 4096, two, P | U);
        CHECK(execute(root, at + i * 0x100000, 0, 0) == 5 && execute(root, at + i * 0x200000 + 4096, 0, 0) == 6, "before remapping, %d", i);
    }
    map4k(root, at, one, P | U);
    for (u64 i = 0; i < 400; i++) {
        *pte_slot(root, at, false) = (i & 1 ? two : one) | P | U;
        invlpg(at);
        u64 r = execute(root, at, 0, 0);
        CHECK(r == 5 + (i & 1), "remapped %d times: %d", i, r);
    }
    *pte_slot(root, at, false) = 0;
    invlpg(at);
    u64 r = execute(root, at, 0, 0);
    CHECK(r == 0x10E && last_cr2 == at && last_rip == at, "unmapped: status %x, address %x", r, last_cr2);

    // New code in a frame has to reach every address it is mapped at.
    for (u64 i = 0; i < 200; i++) {
        exit_code(one, 1000 + (u32)i);
        for (u64 k = 1; k < 4; k++) {
            r = execute(root, at + k * 0x100000, 0, 0);
            CHECK(r == 1000 + i, "written %d times, address %d: %d", i, k, r);
        }
    }
    kprintf("moving-code done, %d spaces, %d failures\n", (u64)SPACES, (u64)fails);
    kexit(fails ? 1 : 0);
}
