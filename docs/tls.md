# Thread Local Storage (TLS)

Aether supports standard x86-64 Thread Local Storage, allowing loaded programs and libraries to declare and access `__thread` variables safely.

## TLS Models
Aether currently supports two compiler TLS models:
1. **Initial-Exec (IE):** A static offset model where variables are accessed at fixed negative offsets relative to `%fs`.
2. **General Dynamic (GD):** A dynamic model utilizing `__tls_get_addr` to defer memory resolution to the runtime linker, using Module IDs and offsets. (Note: Aether intercepts `__tls_get_addr` explicitly to avoid calling the host glibc's implementation).

## Minimal TCB and DTV Layout

Aether implements Variant II of the x86-64 TLS ABI, which places the Thread Control Block (TCB) memory layout immediately following the dynamically calculated TLS blocks in memory. 

To support General Dynamic TLS, the linker constructs a Dynamic Thread Vector (DTV) array directly trailing the Minimal TCB.

```text
      %fs
       │
       ▼
+-----------------+
| Minimal TCB     |
|  tcb (fs:0)     |
|  dtv (fs:8) ----|----+
+----------------+|    |
                  ▼    |
        +------------------+
        | DTV[0] (Counter) | <--- dtv points here
        | DTV[1] (Pointer) |
        | DTV[2] (Pointer) |
        | DTV[3] (Pointer) |
        +------------------+
                  │
                  ▼
        +------------------+
        | Module 1 TLS     |
        | Module 2 TLS     |
        | Module 3 TLS     |
        +------------------+
```

## `%fs` Context Swapping

Because Aether operates as a standard Linux executable mapped alongside a host `glibc`, the CPU's `%fs` register initially points to `glibc`'s TCB. 

Aether intercepts this by caching the host `%fs` and explicitly assigning `%fs` to point to the **Guest Minimal TCB** prior to:
- Executing `INIT_ARRAY` constructors.
- Invoking the guest's executable entry point.

When lazy binding trampolines trigger a return to Aether's internal resolver logic, Aether seamlessly swaps the `%fs` register back to the **Host TCB** to safely execute internal logging and libc routines without segmentation faults.
