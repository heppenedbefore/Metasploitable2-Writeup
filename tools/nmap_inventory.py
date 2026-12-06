#!/usr/bin/env python3
"""Normalize saved, single-host Nmap XML to a minimal service inventory."""
import argparse
import csv
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

HEADER = ('protocol', 'port', 'state', 'service', 'product', 'version')


def clean(value):
    # Exclude control characters, CSV delimiters, and address-like strings.
    # Free-form extrainfo, banners, hostnames and script outputs are never exported.
    value = re.sub(r'\b(?:\d{1,3}\.){3}\d{1,3}\b', '[address]', value or '')
    value = re.sub(r'[^a-zA-Z0-9 ._+()/\[\]-]', ' ', value).strip()[:160]
    return "'" + value if value.startswith(('=', '+', '-', '@')) else value


def inventory(path):
    raw = Path(path).read_bytes()
    if len(raw) > 20_000_000 or b'<!ENTITY' in raw.upper():
        raise ValueError('XML too large or contains entity declarations')
    root = ET.fromstring(raw)
    if root.tag != 'nmaprun':
        raise ValueError('expected Nmap XML')
    hosts = root.findall('host')
    if len(hosts) != 1:
        raise ValueError('expected exactly one host; export each host separately')
    rows = []
    seen = set()
    for p in hosts[0].findall('ports/port'):
        proto = p.get('protocol', '')
        port = int(p.get('portid', '0'))
        if proto not in ('tcp', 'udp', 'sctp') or not 1 <= port <= 65535:
            raise ValueError('invalid protocol or port')
        if (proto, port) in seen:
            raise ValueError('duplicate port')
        seen.add((proto, port))
        state = p.find('state')
        if state is None or state.get('state') != 'open':
            continue
        svc = p.find('service')
        attrs = svc.attrib if svc is not None else {}
        rows.append((proto, port, 'open', *(clean(attrs.get(k)) for k in ('name', 'product', 'version'))))
    return sorted(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('xml', type=Path)
    args = parser.parse_args()
    try:
        rows = inventory(args.xml)
    except (OSError, ValueError, ET.ParseError) as exc:
        print(f'inventory: {exc}', file=sys.stderr)
        return 1
    writer = csv.writer(sys.stdout, lineterminator='\n')
    writer.writerow(HEADER)
    writer.writerows(rows)
    return 0


if __name__ == '__main__':
    sys.exit(main())
