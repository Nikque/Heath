@echo off
setlocal
set "work=pgo.%RANDOM%.%RANDOM%"
mkdir "%work%" || exit /b 1
%* -book-file "%work%\book.pgo" <nul
set "rc=%errorlevel%"
if exist "%work%\book.pgo" del "%work%\book.pgo"
if exist "%work%\book.pgo.store" del "%work%\book.pgo.store"
rmdir "%work%" || exit /b 1
exit /b %rc%
