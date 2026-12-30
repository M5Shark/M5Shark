#!/usr/bin/env python3
"""Makes the speed camera list for the Police Detector.

  tools/speed_cameras/get.py cameras.csv            download the whole world
  tools/speed_cameras/get.py cameras.csv raw.csv    convert a saved download

Copy the result to /police/cameras.csv on the SD card.
Data: (c) OpenStreetMap contributors, ODbL, https://www.openstreetmap.org/copyright
"""
import csv, io, sys, urllib.parse, urllib.request

QUERY = ('[out:csv(::lat,::lon,"maxspeed";false;",")][timeout:170];'
         'node["highway"="speed_camera"];out;')

def kmh(text):
    parts = text.replace("mph", " mph").split()
    if not parts or not parts[0].isdigit():
        return 0                                   # unknown, variable, by zone...
    n = int(parts[0]) * (1.609344 if "mph" in parts else 1)
    return round(n) if 5 <= n <= 200 else 0

def main():
    if len(sys.argv) > 2:
        raw = open(sys.argv[2], encoding="utf-8").read()
    else:
        req = urllib.request.Request("https://overpass-api.de/api/interpreter",
                                     urllib.parse.urlencode({"data": QUERY}).encode(),
                                     {"User-Agent": "speedcam-list/1.0"})
        raw = urllib.request.urlopen(req, timeout=180).read().decode()
    cams = set()
    for row in csv.reader(io.StringIO(raw)):
        try:
            cams.add((round(float(row[0]), 5), round(float(row[1]), 5), kmh(row[2])))
        except (ValueError, IndexError):
            pass
    if len(cams) < 1000 and len(sys.argv) < 3:
        sys.exit("The server sent only %d cameras; try again later." % len(cams))
    with open(sys.argv[1], "w", newline="\n") as f:
        f.write("#sorted by latitude; lat,lon,km/h; (c) OpenStreetMap contributors, ODbL\n")
        for c in sorted(cams):
            f.write("%.5f,%.5f,%d\n" % c)
    print(len(cams), "cameras")

if __name__ == "__main__":
    main()
