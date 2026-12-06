@echo off
chcp 65001 >nul
set "TARGET_DIR=%~dp0"
if "%TARGET_DIR:~-1%"=="\" set "TARGET_DIR=%TARGET_DIR:~0,-1%"

subst Y: /D >nul 2>&1
subst Y: "%TARGET_DIR%"

if %errorlevel% equ 0 (
    echo [SUCCESS] 已成功将当前文件夹映射为 Y 盘！
    echo 路径: "%TARGET_DIR%"
) else (
    echo [ERROR] 映射失败，请检查 Y 盘是否已被占用，或尝试以管理员身份运行。
)
pause
