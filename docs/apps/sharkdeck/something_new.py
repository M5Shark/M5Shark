# Something new
# Learns the air for a minute, then tells you when a new strong signal comes up and stays.
LEARN, STAYS, LOUDER = 60, 10, 35
usual, since, told, seconds = [0.0] * 126, [0] * 126, set(), 0

def heard(d):
    global seconds
    seconds += 1
    levels = d["levels"][:126]
    if seconds <= LEARN:
        for i, v in enumerate(levels):
            usual[i] = max(usual[i], v)
        big("%d s" % (LEARN - seconds), "learning what is normal here")
        graph(usual, "the usual air, 2400 to 2525 MHz")
        return
    for i, v in enumerate(levels):
        since[i] = since[i] + 1 if v > usual[i] + LOUDER else 0
        if not since[i]:
            told.discard(i)
    new = [i for i, s in enumerate(since) if s >= STAYS]
    if new:
        top = max(new, key=lambda i: levels[i])
        big("%d" % (2400 + top), "MHz is new here")
        if not any(abs(top - t) <= 12 for t in told):
            alert("New signal at %d MHz" % (2400 + top))
        told.update(new)
    else:
        big("OK", "nothing new")
    graph(levels, "2400 to 2525 MHz")
