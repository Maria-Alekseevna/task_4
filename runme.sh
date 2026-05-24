#!/bin/bash

set -e

cd "$(dirname "$0")"

exec > >(tee result.txt) 2>&1

make clean
make

rm -f result.txt
rm -f /tmp/brownian_server.log
rm -f /tmp/brownian_socket
rm -f client_*.log
gcc -Wall -Wextra -O2 -o analyze analyze.c

echo "=== Generating numbers file ==="
./generate_numbers > numbers.txt

echo ""
echo "=== Starting server ==="

./server &
SERVER_PID=$!

for i in {1..20}
do
    if [ -e /tmp/brownian_socket ]; then
        break
    fi
    sleep 0.2
done

sleep 1

if ! kill -0 $SERVER_PID 2>/dev/null; then
    echo "Server failed to start"
    exit 1
fi

# TEST 0

echo ""
echo "=== TEST 0: Single client ==="

SINGLE_RESULT=$(echo "0" | ./client | tail -n 1 | tr -d '\r\n')

echo "Expected: 0"
echo "Actual: $SINGLE_RESULT"

if [ "$SINGLE_RESULT" = "0" ]; then
    echo "PASSED"
else
    echo "FAILED"
fi


# TEST 1: Основной тест с 100 клиентами

echo ""
echo "=== TEST 1: 100 clients x 1000 numbers ==="

CLIENTS=100
DELAY=0.1

START=$(date +%s.%N)

PIDS=()

for i in $(seq 1 $CLIENTS)
do
    ./test_client -f numbers.txt -d $DELAY -i $i &
    PIDS+=($!)
done

for pid in "${PIDS[@]}"
do
    wait "$pid"
done

sleep 2

END=$(date +%s.%N)

RESULT=$(echo "0" | ./client | tail -n 1 | tr -d '\r\n')

echo "Expected result: 0"
echo "Actual result: $RESULT"

if [ "$RESULT" = "0" ]; then
    echo "PASSED"
else
    echo "FAILED"
fi


# TEST 2: Проверка стабильности после нагрузки

echo ""
echo "=== TEST 2: Post stress check ==="

POST_RESULT=$(echo "0" | ./client | tail -n 1 | tr -d '\r\n')

echo "Expected: 0"
echo "Actual: $POST_RESULT"

if [ "$POST_RESULT" = "0" ]; then
    echo "PASSED"
else
    echo "FAILED"
fi


# TEST 3: Повторный запуск теста для проверки стабильности без перезапуска

echo ""
echo "=== TEST 3: Repeat test without server restart ==="

sleep 1

PIDS=()

for i in $(seq 1 $CLIENTS)
do
    ./test_client -f numbers.txt -d $DELAY -i $((i+1000)) &
    PIDS+=($!)
done

for pid in "${PIDS[@]}"
do
    wait "$pid"
done

sleep 2

REPEAT_RESULT=$(echo "0" | ./client | tail -n 1 | tr -d '\r\n')

echo "Expected result: 0"
echo "Actual result: $REPEAT_RESULT"

if [ "$REPEAT_RESULT" = "0" ]; then
    echo "PASSED"
else
    echo "FAILED"
fi


# Эксперименты с разными параметрами

echo ""
echo "=== Performance experiments ==="
echo ""

for CLIENTS in 1 10 25 50 75 100
do
    for DELAY in 0 0.2 0.4 0.6 0.8 1.0
    do
        echo "Testing: clients=$CLIENTS, delay=$DELAY"
        
        rm -f client_*.log
        
        PIDS=()
        
        for i in $(seq 1 $CLIENTS)
        do
            ./test_client -f numbers.txt -d $DELAY -i $i &
            PIDS+=($!)
        done
        
        for pid in "${PIDS[@]}"
        do
            wait "$pid"
        done
        
        sleep 0.5
        
        CHECK_RESULT=$(echo "0" | ./client | tail -n 1 | tr -d '\r\n')
        
        if [ "$CHECK_RESULT" != "0" ]; then
            echo "  WARNING: Server state is $CHECK_RESULT, expected 0"
        fi
        
        # Выводим статистику
        if [ -f ./analyze ]; then
            ./analyze
        fi
        
        echo ""
    done
done


{
    echo "=== Brownian Bot Test Report ==="
    echo

    echo "TEST 0: Single client"
    echo "Result: $SINGLE_RESULT"
    echo

    echo "TEST 1: 100 clients x 1000 numbers"
    echo "Result: $RESULT"
    echo

    echo "TEST 2: Post stress check"
    echo "Result: $POST_RESULT"
    echo

    echo "TEST 3: Repeat test without server restart"
    echo "Result: $REPEAT_RESULT"
    echo

    echo "=== Server log analysis ==="
    echo
    
    echo "Server log first entry:"
    head -n 1 /tmp/brownian_server.log

    echo
    echo "Server log last entry:"
    tail -n 1 /tmp/brownian_server.log

    echo
    echo "=== Memory and FD leak analysis ==="
    
    FIRST_LINE=$(grep "FD=" /tmp/brownian_server.log | head -n 1)
    LAST_LINE=$(grep "FD=" /tmp/brownian_server.log | tail -n 1)
    
    echo "First connection log: $FIRST_LINE"
    echo "Last connection log: $LAST_LINE"
    
    FIRST_HEAP=$(echo "$FIRST_LINE" | grep -oP 'HEAP=\K[^ ]+')
    LAST_HEAP=$(echo "$LAST_LINE" | grep -oP 'HEAP=\K[^ ]+')
    
    if [ "$FIRST_HEAP" = "$LAST_HEAP" ]; then
        echo "HEAP check: OK - heap boundary unchanged, no memory leaks"
    else
        echo "HEAP check: WARNING - heap boundary changed from $FIRST_HEAP to $LAST_HEAP"
    fi

    TOTAL_CONNECTIONS=$(grep "client connected" /tmp/brownian_server.log | wc -l)
    echo "Total connections: $TOTAL_CONNECTIONS"
    
    echo
    echo "=== Timing analysis ==="
    if [ -f ./analyze ]; then
        ./analyze
    fi

} | tee result.txt


kill $SERVER_PID 2>/dev/null || true
wait $SERVER_PID 2>/dev/null || true

echo ""
echo "All tests completed! Results saved to result.txt"