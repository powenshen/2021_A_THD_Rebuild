# 2021A THD Rebuild From 21A-1 On STM32

This is a clean restart workspace for rebuilding the 2021 National Undergraduate Electronics Design Contest Problem A THD meter.

## Goal

Use STM32F103VET6 to reproduce the architecture and behavior of the `21A-1` reference project, which originally targets TI components. The STM32 implementation should keep CubeMX-generated low-level code separate from the application logic.

## Included Materials

- `references/信号失真度测量装置（A题）.pdf`: original problem statement.
- `references/21A-1/`: selected reference implementation to study and reproduce.
- `firmware/cubemx_project_baseline/`: existing CubeMX-generated STM32F103VET6 CMake baseline from the previous training project. Treat it as a hardware bring-up reference, not as final business logic.

## Working Rule

Start by reading the problem PDF and `21A-1` report/code. Do not continue piling changes onto the old THD algorithm. Rebuild a small, readable STM32 implementation module by module.
