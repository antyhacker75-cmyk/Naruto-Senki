#!/usr/bin/env python3
"""自动对战测试。先运行 ./build-mac.sh asan。

  ./test-mac.py 输出目录 [--seconds 80] [--speed 4] [--jobs 4] [--input ai|keys] [--shots] [--quit 步骤] 0:Naruto,1:Sakura ...

每个「逗号连起来的列表」由一个进程连续打完，各进程用独立的临时存档，不会碰玩家的存档。
"""
import argparse, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

root = os.path.dirname(os.path.abspath(__file__))
parser = argparse.ArgumentParser()
parser.add_argument("out")
parser.add_argument("plans", nargs="+")
parser.add_argument("--seconds", type=float, default=80)
parser.add_argument("--speed", type=float, default=4)
parser.add_argument("--jobs", type=int, default=4)
parser.add_argument("--input", default="ai")
parser.add_argument("--shots", action="store_true")
parser.add_argument("--quit", default="", help="在第一局的这一步退出：select loading fight pause gear over")
parser.add_argument("--app", default=os.path.join(root, "dist/火影战绩-内存检查.app"))
args = parser.parse_args()
os.makedirs(args.out, exist_ok=True)
# 用一份副本来跑，测试期间重新编译也不影响
app = os.path.join(os.path.abspath(args.out), "test.app")
subprocess.run(["rm", "-rf", app], check=True)
subprocess.run(["cp", "-Rc", args.app, app], check=True)


def run(job):
    index, plan = job
    home = os.path.abspath(os.path.join(args.out, f"home{index}"))
    os.makedirs(os.path.join(home, "Library/Caches"), exist_ok=True)
    log = os.path.join(args.out, f"run{index}.log")
    env = dict(os.environ, CFFIXED_USER_HOME=home, SENKI_AUTOTEST=plan, SENKI_AUTOTEST_SECONDS=str(args.seconds),
               SENKI_AUTOTEST_SPEED=str(args.speed), SENKI_AUTOTEST_INPUT=args.input,
               ASAN_OPTIONS="detect_leaks=0:abort_on_error=0:halt_on_error=0")
    if args.shots:
        env["SENKI_AUTOTEST_SHOTS"] = os.path.abspath(args.out)
    if args.quit:
        env["SENKI_AUTOTEST_QUIT"] = args.quit
    count = plan.count(",") + 1
    limit = 120 + count * (args.seconds / args.speed * 6 + 60)
    with open(log, "wb") as file:
        try:
            code = subprocess.run([os.path.join(app, "Contents/MacOS/hello")], env=env, stdout=file, stderr=file,
                                  timeout=limit).returncode
        except subprocess.TimeoutExpired:
            code = "TIMEOUT"
    text = open(log, "rb").read().decode("utf-8", "replace")
    done = len(re.findall(r"AUTOTEST END ", text))
    return index, plan, code, done, count, text


with ThreadPoolExecutor(args.jobs) as pool:
    results = list(pool.map(run, enumerate(args.plans)))

failed = 0
memory = {}
for index, plan, code, done, count, text in results:
    errors = re.findall(r"SUMMARY: AddressSanitizer: (.*)", text)
    stuck = re.search(r"AUTOTEST (FROZEN|STUCK|OUTSIDE|BADHP|HANG|LOST)|\[LUA ERROR\]", text)
    finished = f"AUTOTEST QUIT at {args.quit}" in text if args.quit else done == count and "AUTOTEST DONE" in text
    good = code == 0 and finished and not errors and not stuck
    failed += not good
    print(f"[{'通过' if good else '失败'}] run{index} 退出码={code} 完成 {done}/{count}  {plan}")
    for line in text.splitlines():
        if re.search(r"AUTOTEST (FROZEN|STUCK|OUTSIDE|BADHP|HANG|LOST)|Assert|\[LUA ERROR\]|runtime error", line):
            print("     ", line.strip()[:200])
    for error in errors:
        memory.setdefault(error, set()).add(index)
print(f"\n内存错误 {len(memory)} 种")
for error, runs in sorted(memory.items()):
    print(f"  {error[:200]}  run{sorted(runs)}")
sys.exit(1 if failed else 0)
