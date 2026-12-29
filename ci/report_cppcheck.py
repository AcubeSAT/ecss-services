#!/usr/bin/env python3
"""Print Cppcheck findings from the XML report."""

import sys
from xml.etree import ElementTree


def main():
    for error in ElementTree.parse(sys.stdin.buffer).findall("errors/error"):
        location = error.find("location")
        prefix = ""
        if location is not None:
            fields = (location.get(name) for name in ("file", "line", "column"))
            prefix = ":".join(filter(None, fields)) + ": "
        print(f"{prefix}{error.get('severity')}: {error.get('msg')} [{error.get('id')}]")


if __name__ == "__main__":
    try:
        main()
    except ElementTree.ParseError:
        sys.exit(1)
