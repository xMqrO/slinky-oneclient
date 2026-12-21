# OneClient 1.8.9 runtime support

The repository contains a dedicated Calamus runtime layer for OneClient 1.8.9. It is isolated from the existing Slinky hook path and uses the deployed intermediary jar as its mapping authority.

## Verified inputs

- Runtime: OneClient 1.8.9, Fabric Loader 0.20.1.
- Namespace: Calamus intermediary Gen2.
- Runtime jar SHA-256: `9946e0eefa255bd275092350efabd5130fdcae1089b7fee7b2e46e9dddebcb24`.
- Required mappings: 14 found, 0 missing.

Regenerate and verify the manifest with:

```powershell
python -B tools/generate_oneclient_calamus_mappings.py `
  --jar "$env:APPDATA\PrismLauncher\instances\OneClient 1.8.9\minecraft\.fabric\remappedJars\minecraft-1.8.9-0.20.1\client-intermediary.jar" `
  --out runtime\oneclient-1.8.9-calamus-mappings.json
python -B tools/verify_oneclient_runtime.py `
  --jar "$env:APPDATA\PrismLauncher\instances\OneClient 1.8.9\minecraft\.fabric\remappedJars\minecraft-1.8.9-0.20.1\client-intermediary.jar" `
  --manifest runtime\oneclient-1.8.9-calamus-mappings.json
```

## Build

Use an x64 LLVM toolchain and the supplied runtime jar:

```powershell
$env:PATH = "C:\Program Files\LLVM\bin;$env:PATH"
cmake -S . -B build\oneclient -G Ninja `
  -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl `
  -DOPENSLINKY_ENABLE_ONECLIENT=ON `
  -DOPENSLINKY_ENABLE_RUNTIME_MAPPING_GENERATION=ON `
  -DOPENSLINKY_ONECLIENT_RUNTIME_JAR="$env:APPDATA\PrismLauncher\instances\OneClient 1.8.9\minecraft\.fabric\remappedJars\minecraft-1.8.9-0.20.1\client-intermediary.jar"
cmake --build build\oneclient --parallel
ctest --test-dir build\oneclient --output-on-failure
```

The built DLL is `build\oneclient\slinky.dll`. The build fails when a required runtime mapping is absent.

At startup, the legacy JIds table is initialized first, then the dedicated backend resolves all 14 Calamus
fields/methods before module state or Java hooks are enabled. The existing `SlinkyHooks13` transformer remains
the single ingress for module tick, input, GUI, packet, and render events; the backend lifecycle does not add a
second transformer or duplicate those events. On teardown it rejects new callbacks, removes the hook boundary,
waits for in-flight callbacks to drain, and releases its class references.

For movement modules, the Calamus bridge patches the actual `C_74425583.m_52468627(FF)V` body and redirects its
`m_66390769(FFF)V` movement call into the existing `hook_move_flying` event. This keeps strafe, acceleration,
no-slow, and related movement modules on the same event path as the supported legacy mappings.

## Injection and unload safety

The existing injector remains the owner of process injection. Confirm the target is the x64 OneClient Java process and do not inject twice. The Windows injector checks the target's loaded modules first, and the DLL has a process-local instance guard as a second line of defense, so a repeated or renamed-DLL injection is rejected before a second set of JVMTI/class hooks can be installed. The backend does not call JNI from `DllMain`; worker threads obtain their own `JNIEnv*`, attach as daemon threads only when needed, and detach only if they attached themselves.

The backend rejects callback entry after stop/reload begins and reports callbacks still in flight. A real runtime unload should only proceed after that count reaches zero. No live PrismLauncher injection test was run in this build environment, so READY, HUD, GL-state restoration, repeated unload, and post-unload Minecraft responsiveness remain integration-test items rather than claimed results.
