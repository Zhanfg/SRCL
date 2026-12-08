# Android integration (planned)
Candidate interfaces: NDK/Bionic, ASharedMemory or memfd when available, authorized FD passing via AIDL/Binder or local IPC. Begin with cooperating native clients. Validate init, device nodes, SELinux enforcing, boot and suspend independently. Ordinary apps cannot install privileged system services by default.
