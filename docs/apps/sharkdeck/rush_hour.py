# Rush hour
# One column for each minute, two hours long: when is the air in this place full?
minutes, now = [], []

def heard(d):
    now.append(100 * sum(1 for v in d["levels"] if v >= 20) / 126)
    if len(now) == 60:
        minutes.append(sum(now) / 60)
        del minutes[:-120], now[:]
    mean = sum(now) / len(now) if now else minutes[-1]
    big("%d%%" % mean, "of 2.4 GHz is in use this minute")
    graph(minutes + [mean], "one column is one minute")
    if minutes:
        show("%d min, fullest %d%%, quietest %d%%" % (len(minutes), max(minutes), min(minutes)))
    else:
        show("the first minute is running")
