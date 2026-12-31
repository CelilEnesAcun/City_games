"""Compare two CityExportLog reports, checking completed turns before final state."""

import argparse
from pathlib import Path
import re
import sys


TURN = re.compile(
    r"Tur (\d+) \| Oyuncu (\d+) \| Zar=\((\d+),(\d+)\) \| YeniKare=(\d+)"
    r" \| Players=\[([^\]]+)\] \| Owners=\[([^\]]+)\] \| (.+)"
)
STATUS = re.compile(
    r"Durum: (InGame|Finished) \| Tur: (\d+)/(\d+) \| AktifOyuncu: (-?\d+)"
    r" \| Kazanan: (-?\d+) \| BitisNedeni: (\w+)"
)


def parse_report(text):
    lines = text.splitlines()
    if len(lines) < 9 or lines[0] != "=== CityGames Mac Raporu ===":
        raise ValueError("CityExportLog raporu bekleniyor")
    status = STATUS.fullmatch(lines[1])
    if not status or not lines[2].startswith("SonZar: ") or lines[3] != "--- Oyuncular ---":
        raise ValueError("Geçersiz maç özeti")
    count = int(status[2])
    if not 0 < count <= int(status[3]):
        raise ValueError("Tamamlanmış tur bulunamadı veya tur sayısı geçersiz")

    owners_at = lines.index("--- Mulk Sahiplikleri ---", 4)
    log_at = lines.index("--- Tur Gunlugu ---", owners_at + 1)
    ids = set()
    for row in lines[4:owners_at]:
        player = re.fullmatch(r"P(\d+) \[.*\] \| Kare=\d+ \| Bakiye=-?\d+ \| .+", row)
        if not player or int(player[1]) in ids:
            raise ValueError("Oyuncu özeti geçersiz")
        ids.add(int(player[1]))
    if not 2 <= len(ids) <= 5 or log_at <= owners_at + 1:
        raise ValueError("Eksik oyuncu veya mülk özeti")

    turns = []
    for row in lines[log_at + 1:]:
        if row == "--- ACityHud EndGame Ekrani Siralamasi ---":
            break
        if not row.strip():
            continue
        number = len(turns) + 1
        match = TURN.fullmatch(row)
        if not match or int(match[1]) != number or int(match[2]) not in ids:
            raise ValueError(f"Tur {number} eksik veya hatalı")
        fields = {"oyuncu": int(match[2]), "zar": (int(match[3]), int(match[4])),
                  "yeni kare": int(match[5])}
        seen = set()
        for entry in match[6].split(","):
            player = re.fullmatch(r"P(\d+)@(\d+):\$(-?\d+)", entry)
            if not player or int(player[1]) in seen or int(player[2]) >= 40:
                raise ValueError(f"Tur {number} oyuncu verisi geçersiz")
            pid, tile, balance = map(int, player.groups())
            seen.add(pid)
            fields[f"P{pid} kare"] = tile
            fields[f"P{pid} bakiye"] = balance
        if seen != ids:
            raise ValueError(f"Tur {number} kadrosu farklı")
        owners = list(map(int, match[7].split(",")))
        if len(owners) != 40 or not set(owners) <= ids | {-1}:
            raise ValueError(f"Tur {number} mülk kaydı geçersiz")
        for tile, owner in enumerate(owners):
            fields[f"kare {tile} sahibi"] = owner
        fields["işlem"] = match[8]
        turns.append(fields)
    if len(turns) != count:
        raise ValueError(f"Özette {count} tur var, günlükte {len(turns)}")
    return turns, lines[1:log_at]


def compare(host, client):
    for number, (left, right) in enumerate(zip(host[0], client[0]), 1):
        for field in dict.fromkeys([*left, *right]):
            a, b = left.get(field), right.get(field)
            if a != b:
                # Free-form messages and summary lines can contain machine names.
                values = "" if field == "işlem" else f" (host={a}, client={b})"
                return f"Tur {number} · {field}{values}"
    a, b = len(host[0]), len(client[0])
    if a != b:
        return f"Tur {min(a, b) + 1} eksik (host={a}, client={b})"
    if host[1] != client[1]:
        return "Tur kayıtları eşleşti ancak son maç özetleri farklı"
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("client", type=Path)
    args = parser.parse_args()
    try:
        if args.host.samefile(args.client):
            raise ValueError("İki farklı kayıt dosyası seçin")
        host, client = [parse_report(p.read_text(encoding="utf-8-sig"))
                        for p in (args.host, args.client)]
    except (OSError, ValueError) as error:
        print(f"Rapor okunamadı. {error}", file=sys.stderr)
        return 2
    difference = compare(host, client)
    if difference:
        print(difference)
        return 1
    print(f"Eşleşti. {len(host[0])} tur ve son maç özeti aynı.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
