"""Random gestures for comparing the design with the simulator: random_steps.py seed count"""
import random, sys
r = random.Random(int(sys.argv[1])); out = ["rest 4"]
for i in range(int(sys.argv[2])):
    if i % 60 == 0: out.append(f"look {i // 60 % 3}")
    k = r.choice(["turn", "turn", "turn", "spin", "press", "press", "hold", "top", "low", "low", "swipe", "swipe", "swipe", "sleep"])
    out.append({"turn": f"turn {r.choice([-3,-2,-1,1,2,3,6])}", "spin": f"spin {r.choice([-12,12,25])} {r.choice([24,60,100])}", "swipe": f"swipe {r.choice([-1,1])}"}.get(k, k))
    out += [f"wait {r.choice([3000, 9000])}" if k != "press" else "wait 9000", "state"]
print("\n".join(out))
