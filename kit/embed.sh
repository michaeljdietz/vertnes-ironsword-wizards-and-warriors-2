#!/bin/sh
# runtime.s -> static const char RUNTIME_SOURCE[] = "...";
name=$(basename "$1" .s | tr '[:lower:]' '[:upper:]')
echo "static const char ${name}_SOURCE[] ="
sed 's/\\/\\\\/g; s/"/\\"/g; s/.*/"&\\n"/' "$1"
echo ';'
