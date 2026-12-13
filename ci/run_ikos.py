#!/usr/bin/env python3
"""Check the x86 bitcode and verify that IKOS follows calls from main."""

import resource
import sqlite3
import subprocess
from contextlib import closing
from pathlib import Path

REPORT = Path("ikos-report")
UNREACHABLE = 3  # ikos.enums.Result in IKOS 3.0


def check_paths(database, required):
    """Require each path from main through a named service method to a reachable check."""
    missing = set(required)
    with closing(sqlite3.connect(f"file:{database}?mode=ro", uri=True)) as db:
        callers = {
            context: (parent, name.split("(")[0])
            for context, parent, name in db.execute("""
                SELECT c.id, c.parent_id, coalesce(f.demangled, f.name)
                FROM call_contexts c JOIN functions f ON f.id = c.function_id
            """)
        }
        checks = db.execute("""
            SELECT DISTINCT c.call_context_id, f.demangled
            FROM checks c JOIN statements s ON c.statement_id = s.id
            JOIN functions f ON s.function_id = f.id
            WHERE c.status != ? AND f.demangled IS NOT NULL
        """, (UNREACHABLE,))
        for context, name in checks:
            path = [name.split("(")[0]]
            while context in callers:
                context, caller = callers[context]
                path.append(caller)
            path.reverse()
            if len(path) < 3 or path[0] != "main":
                continue
            pair = (path[1], path[-1])
            if pair in missing:
                print("Checked " + " -> ".join(path), flush=True)
                missing.remove(pair)
                if not missing:
                    return
    if missing:
        raise SystemExit(f"{database}: missing reachable calls from main: {sorted(missing)}")


def analyze(name, bitcode, *options):
    print(f"Analyzing {bitcode}", flush=True)
    database = REPORT / f"{name}.db"
    report = REPORT / ("ikos-report.txt" if name == "output" else f"{name}.txt")
    subprocess.run(["ikos", *options, "-o", database, bitcode], check=True)
    subprocess.run(["ikos-report", "-o", report, database], check=True)
    return database


def main():
    REPORT.mkdir(exist_ok=True)
    # Keep the per-function checks on the complete executable, including platform code.
    analyze("output", "x86_services.bc", "--proc=intra", "--no-pointer")

    # Linking the dispatcher with every service exhausts memory. Keep direct
    # service calls separate from nested requests. Unlinked calls are external.
    llvm = Path(subprocess.check_output(["ikos-config", "--llvm-bindir"], text=True).strip())
    common = Path("CMakeFiles/common.dir/src")
    services = common / "Services"

    def analyze_calls(name, objects, required):
        bitcode = f"{name}.bc"
        subprocess.run([
            llvm / "llvm-link", "CMakeFiles/x86_services.dir/src/Platform/x86/main.cpp.o.bc",
            common / "Message.cpp.o.bc", common / "ServicePool.cpp.o.bc", *objects, "-o", bitcode,
        ], check=True)
        database = analyze(name, bitcode, "--proc=inter", "-e", "main")
        check_paths(database, required)

    analyze_calls("services", [
        *sorted(services.glob("*.cpp.o.bc")), *sorted((common / "Helpers").glob("*.cpp.o.bc")),
    ], [
        ("TestService::areYouAlive", "TestService::areYouAliveReport"),
        ("ParameterService::reportParameters", "ParameterService::getParameter"),
    ])
    analyze_calls("packets", [
        common / "MessageParser.cpp.o.bc", common / "Helpers/CRCHelper.cpp.o.bc",
        services / "EventActionService.cpp.o.bc", services / "EventReportService.cpp.o.bc",
        services / "TimeBasedSchedulingService.cpp.o.bc",
    ], [
        ("EventActionService::addEventActionDefinitions", "MessageParser::parsePacket"),
        ("TimeBasedSchedulingService::insertActivities", "MessageParser::parsePacket"),
        ("EventReportService::informativeEventReport", "MessageParser::execute"),
    ])


if __name__ == "__main__":
    try:
        main()
    finally:
        peak = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
        print(f"Peak child process memory: {peak / 1024:.1f} MiB")
