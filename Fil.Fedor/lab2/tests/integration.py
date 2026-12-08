import glob
import os
import re
import subprocess
import sys
import tempfile
import time

host_program, client_program = sys.argv[1:]
processes = []


def start(program, *args):
    output = tempfile.TemporaryFile(mode="w+")
    process = subprocess.Popen([program, *map(str, args)], stdout=output, stderr=output)
    processes.append((process, output))
    return process, output


def text(output):
    output.seek(0)
    return output.read()


def wait_for(predicate, timeout=12):
    until = time.monotonic() + timeout
    while time.monotonic() < until:
        if predicate():
            return
        time.sleep(0.02)
    raise AssertionError("Истёк срок ожидания")


def host():
    process, output = start(host_program)
    wait_for(lambda: "Хост включился" in text(output))
    return process, output


try:
    server, output = host()
    time.sleep(3.2)
    assert "Ход " not in text(output), "Игра началась без клиентов"
    clients = [start(client_program, server.pid) for _ in range(3)]
    connected = time.monotonic()
    wait_for(lambda: text(output).count("присоединился") == 3)
    wait_for(lambda: "Спрятались:" in text(output))
    assert time.monotonic() - connected >= 2.8, "Не выдержаны 3 секунды для ввода"
    log = text(output)
    wolf = int(re.search(r"Ход 1\. Волк: (\d+)", log)[1])
    goats = re.findall(r"Козлёнок (\d+): (\d+), (жив|мёртв)", log)
    assert len(goats) == 3 and 1 <= wolf <= 100, log
    hidden = 0
    for pid, number, state in goats:
        assert 1 <= int(number) <= 100
        alive = abs(wolf - int(number)) * 3 <= 70
        assert (state == "жив") == alive
        hidden += alive
    assert f"Спрятались: {hidden}. Попались: {3-hidden}. Мертвы: {3-hidden}." in log
    server.terminate()
    assert server.wait(timeout=8) == 0
    for process, client_output in clients:
        assert process.wait(timeout=8) == 0, text(client_output)
    assert not glob.glob(f"/tmp/ff_lab2_*_{server.pid}_*"), "Не удалены файлы связи"
    assert not glob.glob(f"/dev/shm/sem.ff_lab2_*_{server.pid}_*"), "Не удалены семафоры"

    # При исчезновении хоста клиент прекращает ожидание через 5 секунд.
    server, output = host()
    client, client_output = start(client_program, server.pid)
    wait_for(lambda: "присоединился" in text(output))
    server.kill()
    server.wait(timeout=2)
    before = time.monotonic()
    assert client.wait(timeout=7) != 0
    assert 4 <= time.monotonic() - before <= 6.5
    assert "5 секунд" in text(client_output)

    # Исчезновение клиента отражается у хоста.
    server, output = host()
    client, client_output = start(client_program, server.pid)
    wait_for(lambda: "присоединился" in text(output))
    client.kill()
    client.wait(timeout=2)
    wait_for(lambda: f"Козлёнок {client.pid} завершился" in text(output), 12)
    assert server.poll() is None
    server.terminate()
    assert server.wait(timeout=8) == 0

    for argument in ("0", "-1", "abc", "99999999999999999999999"):
        invalid, invalid_output = start(client_program, argument)
        assert invalid.wait(timeout=2) != 0
        assert text(invalid_output)
finally:
    for process, output in processes:
        if process.poll() is None:
            process.kill()
        process.wait()
        output.close()
        # SIGKILL не позволяет хосту удалить ресурсы, созданные в этом тесте.
        for path in glob.glob(f"/tmp/ff_lab2_*_{process.pid}_*") + glob.glob(
            f"/dev/shm/sem.ff_lab2_*_{process.pid}_*"
        ):
            os.unlink(path)
