#!/usr/bin/env python3
"""Collects the shader descriptions of all runs under work/run into resources/initial_pipeline_cache.db.
Aurora prepares everything in that list in the background when the game starts, so that no picture has to wait for it.
The list holds settings of the graphics chip (how colors and textures are combined), nothing from the disc."""
import glob, os, sqlite3, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
target = R + '/resources/initial_pipeline_cache.db'
found, schema, version = {}, None, 0
for f in [target] + sorted(glob.glob(R + '/work/run/**/pipeline_cache.db', recursive=True)):
    if not os.path.exists(f): continue
    c = sqlite3.connect(f'file:{f}?mode=ro', uri=True)
    before = len(found)
    try:
        schema = schema or c.execute("SELECT sql FROM sqlite_master WHERE name = 'pipeline_cache'").fetchone()[0]
        number = c.execute('SELECT value FROM aurora_schema').fetchone()[0]
        rows = c.execute('SELECT * FROM pipeline_cache').fetchall()
    except (sqlite3.Error, TypeError) as e: print('skipped', os.path.relpath(f, R), e); continue
    for r in rows:
        old = found.get(r[:2])
        if old and (old[2], -old[5]) >= (r[2], -r[5]): continue
        found[r[:2]] = r
    if '-v' in sys.argv or len(found) - before > 20: print(f'{len(rows):5} {len(found) - before:5} new  {os.path.relpath(f, R)}')
latest = {t: max(r[2] for r in found.values() if r[0] == t) for t in {k[0] for k in found}}
rows = sorted((r for r in found.values() if r[2] == latest[r[0]]), key=lambda r: (r[5], r[1]))
os.makedirs(os.path.dirname(target), exist_ok=True)
if os.path.exists(target): os.remove(target)
c = sqlite3.connect(target)
c.execute('CREATE TABLE aurora_schema(value INTEGER)'); c.execute('INSERT INTO aurora_schema VALUES (?)', (number,))
c.execute(schema); c.executemany('INSERT INTO pipeline_cache VALUES (?,?,?,?,?,?)', rows); c.commit(); c.execute('VACUUM'); c.close()
print(len(rows), 'shaders,', os.path.getsize(target) // 1024, 'KB')
