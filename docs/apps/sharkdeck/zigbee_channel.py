# Zigbee channel finder
# Which Zigbee channel is the quietest for lamps and sensors. Leave it on for a minute.
past = {}

def heard(d):
    mean = {}
    for n in (11, 15, 20, 25, 26):
        mhz = 5 * (n - 11) + 5                  # 2400 + this
        now = max(d["levels"][mhz - 1:mhz + 2])
        p = past.setdefault(n, [])
        p.append(now)
        del p[:-60]
        mean[n] = sum(p) / len(p)
        bar("Zigbee %d" % n, mean[n])
    best = min(mean, key=mean.get)
    big("CH %d" % best, "is the quietest for Zigbee")
    show("heard for %d s" % len(past[11]))
