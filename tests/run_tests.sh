#!/usr/bin/env bash
# Простые тесты для myps. Запуск: make test
set -u

BIN=build/myps
PASS=0
FAIL=0

ok()   { PASS=$((PASS+1)); echo "PASS: $1"; }
fail() { FAIL=$((FAIL+1)); echo "FAIL: $1"; }

if [ ! -x "$BIN" ]; then
    echo "Нет $BIN — сначала запустите make"
    exit 1
fi
ok "бинарник собран"

if "$BIN" | grep -q "PID"; then
    ok "табличный режим: есть заголовок"
else
    fail "табличный режим: нет заголовка"
fi

if "$BIN" | grep -q "^Total:"; then
    ok "табличный режим: есть строка Total"
else
    fail "табличный режим: нет строки Total"
fi

MY_PID=$$
out=$("$BIN" -p "$MY_PID")
if echo "$out" | grep -q "$MY_PID"; then
    ok "-p находит живой процесс ($$)"
else
    fail "-p не нашёл процесс $$"
fi

"$BIN" -p 999999999 >/dev/null 2>&1
if [ $? -eq 3 ]; then
    ok "несуществующий PID: код 3"
else
    fail "несуществующий PID: неверный код возврата"
fi

# 5. -s S: вывод не пустой, и в нём есть буква S
if "$BIN" -s S | grep -q "S"; then
    ok "-s S: вывод содержит состояние S"
else
    fail "-s S: пусто или нет S"
fi

if "$BIN" -t | grep -q "^ "; then
    ok "-t: есть отступы (похоже на дерево)"
else
    fail "-t: нет отступов"
fi

"$BIN" -Z >/dev/null 2>&1
if [ $? -eq 2 ]; then
    ok "неизвестный флаг: код 2"
else
    fail "неизвестный флаг: неверный код"
fi

# 8. -w + Ctrl+C: код 130
"$BIN" -w 1 >/dev/null 2>/tmp/myps_err.txt &
WATCH=$!
sleep 2
kill -INT "$WATCH" 2>/dev/null
wait "$WATCH"
if [ $? -eq 130 ]; then
    ok "-w: код 130 по сигналу"
else
    fail "-w: неверный код после SIGINT"
fi

out=$("$BIN" --version 2>&1)
rc=$?


if [ "$rc" -eq 0 ] && [ "$out" = "myps 1.0.0 (matvey, tumen)" ]; then
    ok "--version"
else
    fail "--version: rc=$rc, вывод=$out"
fi


out=$("$BIN" -p 1 --version 2>&1)
rc=$?

if [ "$rc" -eq 0 ] && [ "$out" = "myps 1.0.0 (matvey, tumen)" ]; then

    ok "-p 1 --version"
else
    fail "-p 1 --version: rc=$rc, вывод=$out"
fi

out=$("$BIN" -s S --version 2>&1)
rc=$?

if [ "$rc" -eq 0 ] && [ "$out" = "myps 1.0.0 (matvey, tumen)" ]; then
    ok "-s S --version"
else
    fail "-s S --version: rc=$rc, вывод=$out"
fi

echo
echo "Пройдено: $PASS, провалено: $FAIL"
if [ "$FAIL" -eq 0 ]; then
    echo "Все тесты прошли."
    exit 0
else
    exit 1
fi
