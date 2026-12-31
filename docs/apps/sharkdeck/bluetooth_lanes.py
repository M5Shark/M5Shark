# Bluetooth lanes
# How busy the three channels are where phones, tags and watches call out.
past = []

def heard(d):
    lanes = [(37, 2), (38, 26), (39, 80)]
    now = [max(d["levels"][m - 1:m + 2]) for _, m in lanes]
    for (n, m), v in zip(lanes, now):
        bar("BLE %d, %d MHz" % (n, 2400 + m), v)
    past.append(sum(now) / 3)
    del past[:-60]
    big("%d%%" % past[-1], "of the calling lanes are in use")
    graph(past, "the last minute")
