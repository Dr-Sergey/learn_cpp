# std::execution & Senders/Receivers

The execution model for async work: schedulers, senders, receivers, and structured concurrency.

**Topics:** 19

## Contents

- [Chain senders with then, upon_error, and upon_stopped](Chain_senders_with_then_upon_error_and_upon_stopped.md)
- [Compare std::execution with coroutines and know when to combine them](Compare_stdexecution_with_coroutines_and_know_when_to_combine_them.md)
- [Implement a custom sender type satisfying the sender concept](Implement_a_custom_sender_type_satisfying_the_sender_concept.md)
- [Integrate Asio with P2300 senders via asio::execution](Integrate_Asio_with_P2300_senders_via_asioexecution.md)
- [Understand cancellation in P2300 via stop tokens and stop callbacks](Understand_cancellation_in_P2300_via_stop_tokens_and_stop_callbacks.md)
- [Understand schedulers and execution contexts in std::execution](Understand_schedulers_and_execution_contexts_in_stdexecution.md)
- [Understand structured concurrency with counting_scope and spawn](Understand_structured_concurrency_with_counting_scope_and_spawn.md)
- [Understand the sender/receiver model: what a sender is and what a receiver is](Understand_the_senderreceiver_model_what_a_sender_is_and_what_a_receiver_is.md)
- [Use parallel_scheduler (C++26) for system-wide parallel execution](Use_parallel_scheduler_C++26_for_system-wide_parallel_execution.md)
- [Use schedulers as sender factories and switch context with continues_on](Use_schedulers_as_sender_factories_and_switch_context_with_continues_on.md)
- [Use starts_on, continues_on, and on to control where senders run](Use_starts_on_continues_on_and_on_to_control_where_senders_run.md)
- [Use std::execution::bulk for parallel loop execution over a sender](Use_stdexecutionbulk_for_parallel_loop_execution_over_a_sender.md)
- [Use std::execution::just and just_error to create leaf senders](Use_stdexecutionjust_and_just_error_to_create_leaf_senders.md)
- [Use std::execution::let_value, let_error, and let_stopped for dependent senders](Use_stdexecutionlet_value_let_error_and_let_stopped_for_dependent_senders.md)
- [Use std::execution::when_all to join multiple senders](Use_stdexecutionwhen_all_to_join_multiple_senders.md)
- [Use std::this_thread::sync_wait to drive a sender pipeline synchronously](Use_stdthis_threadsync_wait_to_drive_a_sender_pipeline_synchronously.md)
- [Use stdexec::split to multicast a sender, and know its C++26 replacement](Use_stdexecsplit_to_multicast_a_sender_and_know_its_C++26_replacement.md)
- [Write a P2300-compatible thread pool scheduler from scratch](Write_a_P2300-compatible_thread_pool_scheduler_from_scratch.md)
- [Write coroutines with std::execution::task (C++26)](Write_coroutines_with_stdexecutiontask_C++26.md)

## Notes

- `std::execution` (P2300) provides a structured concurrency model for C++26. It is a significant shift from older async patterns, so the learning curve is real - but the payoff is composability, type safety, and built-in cancellation.
- Senders represent lazy asynchronous work - they describe what to do, not when to do it. Nothing runs until you connect and start them.
- Receivers consume the result of a sender via one of three channels: value, error, or stopped. Every sender must notify its receiver on exactly one of those channels.
- `std::execution::then` chains async operations in a style similar to continuations. Each step transforms the value type, and the entire type chain is checked at compile time.
- Operation states hold the state of an in-flight async operation. They must remain stable in memory from the point `start()` is called until the receiver is notified - do not move them.
- Schedulers represent execution contexts such as thread pools, event loops, and GPU queues. They are the answer to the question "where should this work run?"
- `std::execution::when_all` composes multiple concurrent senders into a single awaitable that delivers all results together.
- Structured concurrency ensures child operations complete before their parent scope exits - there are no "fire and forget" leaks.
- stdexec (from NVIDIA) is the reference implementation ahead of standardization. The namespace is `stdexec::` rather than `std::execution::` in current code.
- The sender/receiver model is designed to replace callbacks, futures, and ad-hoc coroutine wiring for high-performance async code.
