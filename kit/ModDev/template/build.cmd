@echo off
rem Builds the plugin and tests it in the made-up game, without opening the real one. Copies nothing to the game.
rem What it must do is in tests.txt. For only some tests: build.cmd --test NAME
python "%~dp0..\tools\build.py" "%~dp0." %*
