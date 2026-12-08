# Android Native bridge
NDK CMake build, arm64-v8a/API 28 initial target. The native broker uses ordinary process-local pthread synchronization and SCM_RIGHTS. The glibc robust-mutex prototypes remain host comparators. Run srcl_smoke with the matching shared library and writable directory under an authorized test UID. Same-UID app sandbox integration is the initial target; no automatic init/SELinux changes, no system-wide service installation, no security bypass. Actual device execution is separately required.

The independent CMake broker and supervised smoke paths are both cross-built by Android CI using official NDK r27c, archive checksum recorded in the workflow. Cross-build does not substitute for an Android runtime test.
