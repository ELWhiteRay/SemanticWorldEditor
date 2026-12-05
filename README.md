\# SemanticWorldEditor



Ein Prototyp zum Laden semantischer Weltmodelle aus ECWM in Unreal Engine.



\## Voraussetzungen



\- Unreal Engine 5.7



\## Installation und Start



1\. Clone `SemanticWorldEditor` und \[`vcpkg`](https://github.com/microsoft/vcpkg).

2\. Öffne PowerShell im `vcpkg`-Ordner und führe aus:



&#x20;  ```powershell

&#x20;  .\\bootstrap-vcpkg.bat

&#x20;  .\\vcpkg.exe install yaml-cpp:x64-windows-static-md

&#x20;  ```



3\. Setze `YamlDirectory` in `Source/SemanticWorldEditor/SemanticWorldEditor.Build.cs` auf den vollständigen Pfad zum Ordner `installed\\x64-windows-static-md` deiner vcpkg-Installation.

4\. Öffne `SemanticWorldEditor.uproject` und bestätige bei Bedarf die Kompilierung der Projektmodule.

5\. Öffne im \*\*Content Browser\*\* das Level `L\_DesktopPrototype` und klicke auf \*\*Play\*\*.



