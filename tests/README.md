# Scene graph behavior checks

These tests do not create a window or use OpenGL. They cover inherited position,
visibility, nested clipping, children outside parent bounds, transparent ordering,
height-aware culling, early group culling, and independent hierarchy copies/removal.

Run manually in a Visual Studio 2022 Developer PowerShell from the repository root:

```powershell
msbuild tests/SceneGraphTests.vcxproj /p:Configuration=Debug /p:Platform=x64
& "$env:TEMP/SimpleGameSceneGraphTests/Debug/SceneGraphTests.exe"
```

Build and execution were intentionally left to the user, per AGENTS.md.
