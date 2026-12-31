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
    standings = []
    for i, row in enumerate(lines[log_at + 1:], log_at + 1):
        if row == "--- ACityHud EndGame Ekrani Siralamasi ---":
            standings = [s for s in lines[i + 1:] if s.strip()]
            if status[1] != "Finished" or len(standings) != len(ids) + 1:
                raise ValueError("Eksik veya beklenmeyen maç sonu sıralaması")
            screen = re.fullmatch(r"EndScreenVisible=1 \| WinnerPlayerId=(-?\d+) \| Banner=.*", standings[0])
            if not screen or screen[1] != status[5] or int(screen[1]) not in ids | {-1}:
                raise ValueError("Sonuç ekranı ve kazanan tutarsız")
            remaining = ids.copy()
            for rank, entry in enumerate(standings[1:], 1):
                item = re.fullmatch(
                    rf"#{rank} P(\d+) \[.*\] \| Nakit=-?\d+ \| MulkDegeri=-?\d+"
                    r" \| NetDeger=-?\d+ \| Iflas=[01] \| Kopuk=[01]", entry)
                if not item or int(item[1]) not in remaining:
                    raise ValueError(f"Geçersiz sıralama kaydı #{rank}")
                remaining.remove(int(item[1]))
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
    return turns, lines[1:log_at], standings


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
    if bool(host[2]) != bool(client[2]):
        return "Bir kayıtta maç sonu sıralaması eksik"
    for rank, (left, right) in enumerate(zip(host[2], client[2])):
        if left != right:
            return f"Sıralama #{rank} farklı" if rank else "Sonuç ekranı farklı"
    return None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("client", type=Path, nargs="+")
    args = parser.parse_args()
    paths = [args.host, *args.client]
    try:
        if len(paths) > 5:
            raise ValueError("En fazla dört istemci seçin")
        reports = []
        for index, path in enumerate(paths):
            if any(path.samefile(other) for other in paths[:index]):
                raise ValueError("Her oyuncu için farklı bir dosya seçin")
            reports.append(parse_report(path.read_text(encoding="utf-8-sig")))
    except (OSError, ValueError) as error:
        print(f"Rapor okunamadı. {error}", file=sys.stderr)
        return 2
    failed = False
    for number, client in enumerate(reports[1:], 1):
        difference = compare(reports[0], client)
        if difference:
            print(f"İstemci {number} · {difference}")
            failed = True
    if failed:
        return 1
    print(f"Eşleşti. {len(args.client)} istemci, {len(reports[0][0])} tur ve son maç özeti aynı.")
    if reports[0][2]:
        print("Maç sonu ekranı ve sıralama da eşleşti.")
    else:
        print("Ekran sıralaması bu kayıtlarda yok.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
