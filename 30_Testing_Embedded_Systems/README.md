# Testing Embedded Systems

Testing C++ that runs on microcontrollers and other constrained targets: running firmware logic on the host behind a hardware abstraction layer, mocking peripherals and communication buses, testing interrupt handlers and timing constraints, stack and memory budgets, bootloaders and firmware updates, cross-compiled tests under QEMU, hardware-in-the-loop rigs, and the evidence safety standards such as MISRA and AUTOSAR require. General testing techniques (frameworks, mocks, fixtures, coverage, fuzzing) are in Testing & Verification.

**Topics:** 10

## Contents

- [Monitor stack usage and memory leaks in embedded test environments](Monitor_stack_usage_and_memory_leaks_in_embedded_test_environments.md)
- [Set up cross-compilation testing with QEMU for ARM targets](Set_up_cross-compilation_testing_with_QEMU_for_ARM_targets.md)
- [Test communication protocols (SPI, I2C, UART) with mock drivers](Test_communication_protocols_SPI_I2C_UART_with_mock_drivers.md)
- [Test embedded bootloaders and firmware update paths](Test_embedded_bootloaders_and_firmware_update_paths.md)
- [Test embedded C++ code on host with hardware abstraction layers](Test_embedded_C++_code_on_host_with_hardware_abstraction_layers.md)
- [Test interrupt service routines (ISR) and real-time constraints](Test_interrupt_service_routines_ISR_and_real-time_constraints.md)
- [Test memory-constrained embedded code with custom allocators](Test_memory-constrained_embedded_code_with_custom_allocators.md)
- [Test safety-critical C++ code for MISRA and AUTOSAR compliance](Test_safety-critical_C++_code_for_MISRA_and_AUTOSAR_compliance.md)
- [Use Hardware-in-the-Loop (HIL) testing for embedded C++ systems](Use_Hardware-in-the-Loop_HIL_testing_for_embedded_C++_systems.md)
- [Use mock objects to simulate hardware peripherals in embedded testing](Use_mock_objects_to_simulate_hardware_peripherals_in_embedded_testing.md)

## Notes

- Run as much as possible on the host. Business logic, protocol parsing and state machines do not need the target, once hardware access sits behind an interface.
- Mock the peripheral at the register or driver boundary, not deep inside the logic, so the same tests can later run against real hardware.
- Interrupt handlers and timing need tests on the target or an emulator. Host tests cannot show preemption or real latencies.
- Track stack depth and heap use per test. On a microcontroller, running out of memory is a functional failure, not a slowdown.
- Test the failure paths of firmware updates (power loss mid-write, corrupt images, rollback). They are what decide whether a device can be bricked.
- QEMU catches architecture-specific bugs (alignment, endianness, word size) cheaply in CI. Hardware-in-the-loop catches the rest, on a schedule.
