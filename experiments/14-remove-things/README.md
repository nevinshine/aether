# Experiment 14: Remove Things

## The Goal
Determine the absolute minimum ELF required for the kernel to successfully start a process. We will progressively strip out metadata and see when it finally breaks.

## The Hypothesis
The kernel needs surprisingly little information to start a process. We predict that if we strip all section headers, debug symbols, and symbol tables, the executable will still run perfectly because the kernel only cares about `PT_LOAD` segments and `e_entry`.

## Test Plan
Using tools like `strip` and `objcopy`, we will strip:
1. Debug symbols
2. `.symtab`
3. `.strtab`
4. Section headers entirely

And verify execution at each step!
