# Independent reproduction protocol

The host comparators and native runtimes are distinct implementations. Freeze a commit before testing. Run GCC and Clang in optimized and sanitizer configurations, then repeat all three benchmarks, recording raw CSV, toolchain and host details. Use the manual Independent repeated validation workflow or bash verification/repeat.sh 3 /absolute/output. A failure is not discarded; collect partial artifacts and investigate. Compare independently rerun throughput medians and variability; do not reuse calibration as validation.

Android: build both native runtimes for ARM64 with the pinned NDK, then execute them under an authorized non-root test UID on actual hardware. Build success alone is not runtime success. Test both file identity/aliasing and process death. Test suspend/resume and power separately against matched baseline workload. Record Android build, exact kernel commit, thermal conditions, elapsed time, CPU time and measured energy where available. No energy claim until measured.

Kernel probe: independently compile for each exact configured target KDIR with Module.symvers, record source hash, compiler, required symbols and KMI comparison. Host module is not an Android module. Device deployment requires existing authorization, signature and matching ABI. Do not bypass verification. The probe exposes only its own ABI and has no resource interposition capability.

Paper: evidence ledger and source review precede full manuscript. Run the editorial and corpus checks against lawful reference full texts, document coverage and manually review flags. No claims of verified originality or full-text screening before that process.
