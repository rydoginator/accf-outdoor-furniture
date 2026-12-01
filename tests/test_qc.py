"""Verify QC persistence and regression comparison without recording gameplay claims."""
from _paths import ROOT, SOURCE, QC
import tempfile
import json
from pathlib import Path
import app

with tempfile.TemporaryDirectory() as temp:
    app.DATA = Path(temp)
    app.DB = app.DATA / 'qc.sqlite3'
    app.BUILD_MANIFEST = app.DATA / 'builds.json'
    app.BUILD_MANIFEST.write_text(json.dumps([{'version':'0.01','build_id':'local-12345678',
                                               'built_at_utc':app.now(),'release_kind':'public','build_label':'v0.01'}]), encoding='utf-8')
    db = app.connect()
    try:
        assert len(app.rows(db, 'SELECT * FROM tests')) >= 65
        assert db.execute("SELECT count(*) FROM tests WHERE id LIKE 'ACTOR-CAP-%'").fetchone()[0] == 14
        assert db.execute("SELECT count(*) FROM tests WHERE id LIKE 'ACTOR-DUP-%'").fetchone()[0] == 11
        assert db.execute("SELECT count(*) FROM tests WHERE id LIKE 'ftr-sfx-%'").fetchone()[0] == 152
        assert db.execute("SELECT count(*) FROM tests WHERE id LIKE 'item-%'").fetchone()[0] > 1000
        assert len(app.rows(db, 'SELECT * FROM bugs')) == 15
        assert db.execute("SELECT count(*) FROM tests WHERE id IN ('indoor-pickup-target','placed-item-bubble','pass-through-grab','initial-rotation','rotation-item-id-save')").fetchone()[0]==5
        assert db.execute("SELECT count(*) FROM tests WHERE id IN ('furniture-place-animation','furniture-pickup-animation')").fetchone()[0]==2
        assert db.execute("SELECT count(*) FROM tests WHERE id='froggy-chair-sound'").fetchone()[0]==1
        assert db.execute("SELECT count(*) FROM tests WHERE id IN ('viewport-center','viewport-memory-pressure')").fetchone()[0] == 2
        assert db.execute("SELECT status FROM bugs WHERE id='STORAGE-CLOSE-001'").fetchone()[0]=='Fixed — awaiting QC'
        assert db.execute("SELECT status FROM bugs WHERE id='CANNON-FLIGHT-001'").fetchone()[0]=='Fixed — awaiting QC'
        first = app.submit(db, {'version':'0.01','build_id':'local-12345678','tester':'fixture','platform':'Dolphin',
                                'results':{'core-placement':'pass'}})
        assert db.execute('SELECT build_id FROM sessions WHERE id=?',(first,)).fetchone()[0] == 'local-12345678'
        second = app.submit(db, {'version':'0.01','tester':'fixture2','platform':'Wii',
                                 'results':{'core-placement':'fail'}})
        unnamed = app.submit(db, {'version':'0.01','platform':'Dolphin',
                                  'results':{'gyroid-switch':{'status':'fail','notes':'Expected: dance. Observed: static <model> & silence.'}}})
        assert db.execute('SELECT notes FROM results WHERE session_id=?',(unnamed,)).fetchone()[0]=='Expected: dance. Observed: static <model> & silence.'
        page=app.home_page(db)
        assert 'name="build_id" value="local-12345678"' in page and 'v0.01' in page
        assert 'Reason failed / observed result' in page and 'Expected result:' in page and 'name="reason:gyroid-switch"' in page
        assert db.execute('SELECT tester FROM sessions WHERE id=?',(unnamed,)).fetchone()[0] == 'Anonymous'
        assert first != second
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id LIKE 'STREAM-%'").fetchone()[0]==8
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id LIKE 'AUDIO-%'").fetchone()[0]==4
        assert len(app.rows(db,'SELECT * FROM sessions')) == 3
        assert len(app.rows(db,'SELECT * FROM results')) == 3
        assert len(app.rows(db,'SELECT * FROM sessions WHERE platform=?',('Wii',))) == 1
        db.execute('INSERT INTO revisions(version,created_at) VALUES (?,?)', ('0.02', app.now()))
        app.submit(db, {'version':'0.02','tester':'fixture','platform':'Dolphin',
                        'results':{'core-placement':'fail'}})
        changes = app.compare(db, '0.01', '0.02')
        assert len([r for r in changes if r['change']=='regression']) == 1
        assert len([r for r in changes if r['platform']=='Wii' and r['change']=='regression']) == 0
    finally:
        db.close()
    db = app.connect()
    try:
        assert len(app.rows(db,'SELECT * FROM results')) == 4
        db.execute("DELETE FROM tests WHERE id LIKE 'AUDIO-%' OR id='STREAM-008'")
        db.execute('PRAGMA user_version=7');db.commit()
    finally:
        db.close()
    db=app.connect()
    try:
        assert db.execute('PRAGMA user_version').fetchone()[0]==20
        assert db.execute("SELECT status FROM bugs WHERE id='CHAIR-SOUND-001'").fetchone()[0]=='Implemented; awaiting gameplay QC'
        assert db.execute("SELECT status FROM bugs WHERE id='VIEWPORT-001'").fetchone()[0]=='Implemented; awaiting gameplay QC'
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id='stereo-state-pressure'").fetchone()[0]==1
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id IN ('design-displays','wearable-displays')").fetchone()[0]==2
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id='inventory-handoff-latency'").fetchone()[0]==1
        assert db.execute("SELECT status FROM bugs WHERE id='INVENTORY-HANDOFF-001'").fetchone()[0]=='Implemented; awaiting gameplay QC'
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id='riivolution-options'").fetchone()[0]==1
        assert db.execute("SELECT status FROM bugs WHERE id='RIV-001'").fetchone()[0]=='Fixed — awaiting QC'
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id='storage-close-position'").fetchone()[0]==1
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id='bed-roll'").fetchone()[0]==1
        assert db.execute("SELECT COUNT(*) FROM tests WHERE id LIKE 'AUDIO-%'").fetchone()[0]==4
        assert len(app.rows(db,'SELECT * FROM results'))==4
    finally:
        db.close()
    # Exercise the real HTML form handler against the isolated temporary DB.
    import threading,urllib.request,urllib.parse
    server=app.ThreadingHTTPServer(('127.0.0.1',0),app.Handler)
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    try:
        endpoint='http://127.0.0.1:'+str(server.server_port)
        fields={'platform':'Dolphin','region':'RUUE01','game_revision':'Rev 0','build_id':'local-12345678','core-placement':'fail',
                'reason:core-placement':'Expected: place once. Observed: <missing> & no model.'}
        request=urllib.request.Request(endpoint+'/submit',data=urllib.parse.urlencode(fields).encode())
        with urllib.request.urlopen(request) as response:assert response.status==201
        db=app.connect()
        try:
            assert db.execute("SELECT COUNT(*) FROM results WHERE notes=?",(fields['reason:core-placement'],)).fetchone()[0]==1
        finally:db.close()
    finally:
        server.shutdown();server.server_close();thread.join()
print('PASS: QC database migration, isolated submissions and persistence')
