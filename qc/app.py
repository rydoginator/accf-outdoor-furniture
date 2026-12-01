"""Local QC portal and machine-readable CLI. Run: python qc/app.py serve."""
import argparse
import html
import json
import sqlite3
import uuid
from contextlib import closing
from datetime import datetime, timezone
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import urlparse

ROOT = Path(__file__).resolve().parent.parent
DATA = ROOT / 'qc/data'
DB = DATA / 'qc.sqlite3'
CATALOG = ROOT / 'qc/catalog.json'
BUILD_MANIFEST = ROOT / 'qc/builds.json'
STYLE = ROOT / 'qc/style.css'
VERSION = (ROOT / 'VERSION').read_text().strip()

CASES = [
    ('indoor-pickup-target','Use Y from the front, sides, diagonals and covered cells of 1x1/1x2/2x2 furniture, including model-only objects. Compare indoor reach, check corners blocked by terrain, full pockets, cancelled requests and two matching local coordinates in different acres. Ordinary drops and holes retain native targeting.','original indoor getDirUnit search order, 48-unit reach and canPass geometry now feed full-world anchor lookup; original native inventory request and PICK_UP_REACH state retained; gameplay QC pending'),
    ('placed-item-bubble','Stand facing each placed furniture type and its secondary footprint cells: no overhead item-name bubble. Face ordinary dropped furniture/leaves and other drops: their native names still appear; indoor labels remain unchanged.','only the town dObjBal::show call in player updateObjBalloon is adapted, using the verified r29 player and full-world placement lookup; gameplay QC pending'),
    ('pass-through-grab','Walk through wheat fields and other BITM pass-through furniture; A cannot grab/push/pull/rotate them, while Y can still pick them up. Confirm native contact behavior still runs and ordinary solid furniture remains grabbable.','A-grab acquisition rejects m_ftrPassThru; pickup remains enabled and active placement/removal transitions cannot be grabbed or picked up early; gameplay QC pending'),
    ('initial-rotation','Place furniture in all four facing directions and near quantization boundaries. New furniture faces the player using native getDir(facing+0x8000), with native 0/2/1/3 rotation fallback order. Rectangular footprints must rotate before collision checks; existing furniture, push/pull and manual rotation remain correct.','native direction function reused; collision preflight plans a native rotated item ID and commits it only when the original placement task succeeds; gameplay QC pending'),
    ('rotation-item-id-save','Cold-load an existing save, verify existing rotations, then place/rotate/move more than 128 pieces where space/memory permit. Save and restart: fg_furniture.dat item IDs retain low-bit rotations, models and footprints agree, songs/switches remain intact, and rvforest has no placed furniture. Test conflict recovery with a vanilla drop.','v2 bank reserved ROT1 flag identifies native rotation IDs; legacy marker/state rotations migrate on load; canonical item IDs are dynamically allocated across the existing town save cells without consuming actor or interaction slots; gameplay QC pending'),
    ('furniture-place-animation','Place furniture from pockets and all design forms: native field item flight completes, then active furniture bounces into place; model-only furniture grows into place. Check 1x1/1x2/2x2, rotations, duplicate items, camera pressure and 64 reservations. Failed placement must keep the item and play no new animation; returning to an area must not replay placement.','successful native foreground task commits now trigger native APPEAR state or a model-only scale adapter; explicit flying icons cannot create furniture actors; automated PowerPC transaction/lifetime checks pass; visual gameplay QC pending'),
    ('furniture-pickup-animation','Pick up active and model-only furniture from each occupied footprint cell: furniture shrinks away, the original player pickup/item-to-pocket sequence completes, and exactly one inventory item is received. Check full pockets, cancelled swaps, two identical pieces, immediate anchor reuse and scene changes; never exceed 64 reservations while deletion finishes.','native REMOVE state or model-only shrink retains visual ownership after field removal; native inventory/task/player animation path preserved; temporary footprint reservation prevents reuse during removal; visual gameplay QC pending'),
    ('froggy-chair-sound','From a fresh boot, sit on and stand from the froggy chair using front and side entries in all rotations; hear its distinct sit/stand sounds once each. Repeat under actor pressure, then check ordinary chairs, movement sounds and stereo playback.','native BITM profile 4 resolves SE_BU_BU_SIT 0x1B84 and SE_BU_BU_STANDUP 0x1B85; chair adapter now preloads selective native sequence/bank/wave files and retries delayed cues; gameplay QC pending'),
    ('viewport-center','Use NOT RENDERING CLOSE TO PLAYER: central furniture and furniture touching the player load before edge gyroids. Move the camera/player through the cluster; both models and actors reprioritize without pickup, lost records or duplicate actors.','snapshot has 28 active gyroid actors and 30 gyroid model resources, below the actor cap; screen projection/contact priority and lower-priority resource eviction implemented; gameplay QC pending'),
    ('viewport-memory-pressure','Under model-memory pressure, edge gyroids yield their resources and actors to central furniture. Active seats/beds, grabs, menus and cannon flight stay pinned; deleting actors still count toward 64 until teardown. Return to the edge and verify recovery.','host cache-pressure and packaged PowerPC 64-reservation scheduler/deletion regressions cover admission and cleanup; native service boundaries mocked; gameplay QC pending'),
    ('stereo-state-pressure','In the crowded supplied town, select a song on the formerly failing stereo and reopen its menu; selection remains. Stop it while another nearby stereo plays, walk between sources, enter/exit a building and save/restart. Preserve distant selections, rotations and changed furniture switches; no repeated song restarts.','paired snapshots show all 128 interaction-state records occupied, a working stereo record and no record for the failing stereo; BITM-default reclamation implemented without changing spatial playback or sidecar layout; gameplay QC pending'),
    ('design-displays','Design tab: retain Display on ground and Wear; use Place on ground submenu for easel, shirt, hat and umbrella. Compare patterns and owner/order with indoor displays; rotate/move/pick up, edit/reorder the source design, stream away/back, and cold-restart. Reject occupied/low-memory placements without losing the design.','native design submenu, vanilla player/design order references and foreground transaction implemented; native display actors and private fallback texture binding added; gameplay QC pending'),
    ('wearable-displays','Place regular shirts, hats (including mandarin hat), accessories, umbrellas, flowers, artwork and Able Sisters designs as native indoor display objects. Verify native mannequin/stand, switching, duplicate items, rotation/pickup, model-only fallback at 64 reservations, streaming and sidecar-only persistence.','native display profiles admitted; mannequin/design resource binding and no-resource actor readiness implemented; model-only accessory stands remain incomplete; gameplay QC pending'),
    ('inventory-handoff-latency','From a fresh boot, insert/confirm/cancel/eject stereo media repeatedly: catalog and pocket picker open promptly without pressing B; no multi-second pause, HUD flash, movement unlock, or duplicated/lost song.','menu ownership now prevents native UI tab reopening; supplied snapshots had UI tag IDLE during furniture ownership; gameplay QC pending'),
    ('display-kinds','Fish/insect menu: Place on ground appears even without Drop; Release and Show off remain. Also place fossils/shells; check native models/animation, footprint, movement/rotation/pickup, identical copies, 64-actor model-only fallback, scene return and restart. Ordinary drops/buried items remain vanilla.','Drop-dependent menu hook replaced; display classifier shared through rendering/sidecar and verified against pickup assembly; gameplay QC pending'),
    ('stereo-transfer','Insert one song: native Choose a song picker shows only Quit/Confirm, removes the selected pocket item once, returns to catalog and plays it. Eject once, confirm exactly one pocket copy; cancel and repeat without unlocking movement or revealing HUD during handoffs.','native UI handoff correction implemented; inventory duplication reproduction pending'),
    ('bed-root','Compare supplied indoor/outdoor recordings in all rotations: resting alignment, smooth entry/roll/exit, no jump when changing animation; chair regressions included.','original native player entry/roll/rejection/exit states now execute; outdoor BED_WAIT lookup and root predicate adapted; gameplay QC pending'),
    ('tv-vcr','Tap TV/VCR before and after model loading; power/interaction pose, native TV audio and VCR model animation should respond independently on duplicate items. Compare Robo/Snowman TV body and screen brightness indoors/outdoors.','metadata TV classification corrected; brightness cause remains under investigation'),
    ('riivolution-options','Load the mod in Dolphin: exactly one Outdoor Furniture option appears; Enabled is the default; Disabled appears once.','installer XML choice index and root/nested duplicate cleanup automated; Dolphin menu confirmation pending'),
    ('storage-close-position','Fresh boot without using a chair/bed: open and close each storage type, stay at the interaction position with finite coordinates and restored movement; repeat after a bed/chair action without teleporting.','implemented; gameplay QC pending'),
    ('cannon-flight','Fire outdoor cannon across rivers/cliffs/scenery: Bullet Bill follows the full original animation off screen, then resets and can fire again. Indoor cannon still stops at its original room boundary.','implemented; gameplay QC pending'),
    ('native-torch','A stalled furniture model must not block a nearby tiki torch actor; verify flame animation and continuous sound.','implemented; gameplay QC pending'),
    ('native-cannon','Tap cannon: native Bullet Bill visibility/movement, sound, reset and repeated firing; indoor cannon remains unchanged.','implemented; gameplay QC pending'),
    ('native-walk-through','Walk through pass-through furniture such as wheat fields; native contact animation runs when an actor is available, while model-only objects remain walkable.','implemented; gameplay QC pending'),
    ('interaction-timing','Short tap commits at native animation frame 5 and returns to idle on the next update; long grab/push/pull/rotation controls are unchanged.','implemented; gameplay QC pending'),
    ('storage-animation','Dresser, wardrobe and armoire: player and furniture open, wait during storage, play the complete closing animation, then return to idle and unlock; deposits/withdrawals and pickup guard remain intact.','original native CHEST_OPEN/WAIT/CLOSE player states now execute; PowerPC checks verify reverse mode, final-frame start and stop-gated idle; gameplay QC pending'),
    ('bed-roll','Roll both directions within double beds and onto aligned neighboring beds in all rotations; wrong-facing beds, solid obstacles and occupied destinations play rejection without displacement.','implemented; gameplay QC pending'),
    ('seat-walkable','Exit beds/chairs onto walkable dropped/buried items, flowers, weeds and pass-through furniture; reject trees, solid furniture, height changes, entrances and occupied destinations.','implemented; gameplay QC pending'),
    ('abd','Outdoor ABD: native greeting, account balance, deposit/withdraw/pay choices, cancel and return control; verify native transaction results and indoor behavior.','implemented; gameplay QC pending'),
    ('STREAM-001','Move furniture off screen: unpinned models, controllers and actors unload after the edge margin/grace; return recreates them without leaves.','implemented; gameplay QC pending'),
    ('STREAM-002','Off-screen unpinned actors retire continuously; visible nearby placements receive freed slots across acre boundaries.','implemented; gameplay QC pending'),
    ('STREAM-003','Pan across acre boundaries: use the native camera frustum and prioritize both actors and shared models by screen-center distance, with a player-contact boost. Edge gyroids have no special priority.','implemented; gameplay QC pending'),
    ('STREAM-004','Exceed 64 active candidates: keep furniture models visible without actors; never exceed 64 reservations.','implemented; gameplay QC pending'),
    ('STREAM-005','Pick up, push, pull and rotate a model-only item; collision and inventory remain synchronized.','implemented; gameplay QC pending'),
    ('STREAM-006','Tap a model-only interactive item: prioritize its actor and apply the requested switch once; movement or pickup must not apply a stale tap.','implemented; gameplay QC pending'),
    ('STREAM-007','Camera movement during an interaction: pin the used furniture until safe completion while releasing other off-screen resources.','implemented; gameplay QC pending'),
    ('STREAM-008','Low total or contiguous memory: reject both new models and repeated cached furniture without item loss, duplication or grid changes.','implemented; gameplay QC pending'),
    ('AUDIO-001','Tap instruments from distinct categories: player interaction animation, native town-tune notes and repeated taps work outdoors.','implemented; gameplay QC pending'),
    ('AUDIO-002','Switch several ordinary furniture types: native on/off, frame and continuous sounds follow individual actor state.','implemented; gameplay QC pending'),
    ('AUDIO-003','Leave and return to sounding furniture; enter buildings and return: sounds clean up and restore, indoor audio and stereo music remain intact.','implemented; gameplay QC pending'),
    ('AUDIO-004','More than 64 visible actors: tap a model-only instrument; prioritize it and dispatch once without stale taps after movement or pickup.','implemented; gameplay QC pending'),
    ('bed-origin','Compare same bed indoors/outdoors: long-axis model center, selected double-bed row, native entry/exit and all rotations.','implemented; gameplay QC pending'),
    ('core-placement', 'Place outdoor furniture', 'historically verified'),
    ('core-pickup', 'Pick up outdoor furniture', 'historically verified'),
    ('core-movement', 'Push and pull exactly one tile', 'historically verified'),
    ('core-rotation', 'Rotate rectangular furniture from both halves', 'unverified'),
    ('core-streaming', 'Leave and return to active region', 'historically verified'),
    ('chair-sit', 'Sit and stand from each supported chair side', 'historically verified'),
    ('bed-entry', 'Enter pillow-side bed half from both sides and four rotations', 'known failure'),
    ('bed-rest', 'Remain in bed and roll without clipping', 'incomplete'),
    ('bed-exit', 'Exit each side without teleporting', 'known failure'),
    ('gyroid-switch', 'Switch gyroid with A/C', 'known failure'),
    ('gyroid-dance', 'Gyroid dance and rhythm audio', 'known failure'),
    ('instrument-play', 'Play several instrument categories', 'unverified'),
    ('music-box', 'Open, play melody, and close music box', 'unverified'),
    ('stereo', 'Select K.K. song and maintain playback through menus', 'historically verified'),
    ('storage', 'Deposit and withdraw from outdoor storage', 'historically verified'),
    ('tv', 'Switch television picture and audio', 'historically verified'),
    ('title-demo', 'Show placed furniture in title demonstration', 'unverified'),
    ('indoor', 'Use indoor furniture normally', 'historically verified'),
    ('ACTOR-CAP-001', 'One placed item creates one correct native actor; no duplicate legacy model or collision.', 'unverified'),
    ('ACTOR-CAP-002', '63 active items, place one more successfully; counters reach 64, never 65.', 'unverified'),
    ('ACTOR-CAP-003', 'With 64 native reservations, place a 65th item as a model-only object; no 65th actor, no leaf, normal inventory transaction. Actual allocation failure still rejects safely.', 'unverified'),
    ('ACTOR-CAP-004', 'Load a viewport with 65 or more placed records; all available models render, at most 64 native reservations, excess model-only placements retained.', 'unverified'),
    ('ACTOR-CAP-005', 'Model-only furniture keeps its model and pickup/movement: solid metadata retains collision; pass-through metadata remains walkable. No native actor sound/effects or duplicate rendering.', 'unverified'),
    ('ACTOR-CAP-006', 'Remove/unload one active actor; a safe pending instance activates once a slot is actually free.', 'unverified'),
    ('ACTOR-CAP-007', 'Move across regions containing more than 64 total placed items; nearby items activate without a global town limit.', 'unverified'),
    ('ACTOR-CAP-008', 'Walk repeatedly along the admission boundary; no flicker, repeated spawning, frame-time spikes, or error spam.', 'unverified'),
    ('ACTOR-CAP-009', 'While sitting, lying, grabbing, pushing, rotating or using a menu, pressure the pool; the pinned actor and necessary dependencies are not evicted.', 'unverified'),
    ('ACTOR-CAP-010', 'Pending solid furniture overlaps a player/NPC; activation waits until safe, no trapping or teleportation.', 'unverified'),
    ('ACTOR-CAP-011', 'Force resource/registration failure during creation; roll back reservation, retain existing placements, preserve inventory for rejected new placement, report correct reason.', 'unverified'),
    ('ACTOR-CAP-012', 'Rapid create/delete/reenter cycles; creating and deleting reservations count toward 64 until genuinely released, no stale handles or memory leaks.', 'unverified'),
    ('ACTOR-CAP-013', 'Enter/exit buildings, title demo, save/quit/reload and mod-disabled fallback; no orphan actors, indoor regressions, or placement loss. Test permanent state only to the extent implemented.', 'unverified'),
    ('ACTOR-CAP-014', 'Stress mixed complex furniture, 64 identical items and 64 distinct items where memory permits; distinguish actual heap/sound limitations from native slot exhaustion; record FPS, memory and peak slot count.', 'unverified'),
    ('ACTOR-DUP-001', 'Request the same placement multiple times in the same frame and subsequent frames; exactly one reservation and actor.', 'unverified'),
    ('ACTOR-DUP-002', 'Register the same actor pointer twice through the verified registry path; no extra slot.', 'unverified'),
    ('ACTOR-DUP-003', 'Two identical TVs, gyroids, chairs and other items at different positions; separate actors and independent applicable interaction state, shared immutable assets.', 'unverified'),
    ('ACTOR-DUP-004', 'Two instances sharing local coordinates in different acres; interactions, collisions and removal target the correct full-world instance.', 'unverified'),
    ('ACTOR-DUP-005', '1x2 and 2x2 furniture accessed from every occupied tile; one actor per instance, correct footprint and native pivot.', 'unverified'),
    ('ACTOR-DUP-006', 'Move/rotate across an acre boundary; old anchor removed, new anchor and full footprint correct, state retained, no duplicate actor.', 'unverified'),
    ('ACTOR-DUP-007', 'Pick up one of two identical items; the other remains functional and shared resources remain valid.', 'unverified'),
    ('ACTOR-DUP-008', 'Reuse a released slot for a different item; stale callbacks, handles and footprint cleanup cannot modify the new actor.', 'unverified'),
    ('ACTOR-DUP-009', 'Unload/reload identical items repeatedly; no duplicate actors, models, audio, effects or stale collision.', 'unverified'),
    ('ACTOR-DUP-010', 'Tabletop and support at the same world coordinates on distinct layers; correct identity and lifecycle for both; mark blocked if tabletop support is not implemented.', 'unverified'),
    ('ACTOR-DUP-011', 'Failed or interrupted movement/rotation/pickup does not duplicate or lose furniture, reserve extra slots, or corrupt the registry.', 'unverified'),
    ('sidecar-migrate', 'Save a placed and a dropped item, then check the same tiles with the mod off and on after a cold boot', 'unverified'),
    ('sidecar-rating', 'Compare the town rating with placed furniture and ordinary dropped items in the same acre', 'unverified'),
    ('save-restart', 'Restart game and confirm furniture placement', 'historically verified'),
]


def now():
    return datetime.now(timezone.utc).isoformat()


def connect():
    """Open the local QC database and apply any schema migration."""
    DATA.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(DB)
    db.row_factory = sqlite3.Row
    db.execute('PRAGMA foreign_keys=ON')
    if db.execute('PRAGMA user_version').fetchone()[0] == 0:
        db.executescript('''
        CREATE TABLE revisions(version TEXT PRIMARY KEY, created_at TEXT NOT NULL, artifact TEXT);
        CREATE TABLE tests(id TEXT PRIMARY KEY, title TEXT NOT NULL, evidence TEXT NOT NULL);
        CREATE TABLE sessions(id TEXT PRIMARY KEY, version TEXT NOT NULL REFERENCES revisions(version), tester TEXT NOT NULL,
          platform TEXT NOT NULL, dolphin_version TEXT, region TEXT NOT NULL, game_revision TEXT NOT NULL,
          hardware TEXT, notes TEXT, created_at TEXT NOT NULL);
        CREATE TABLE results(session_id TEXT NOT NULL REFERENCES sessions(id), test_id TEXT NOT NULL REFERENCES tests(id),
          status TEXT NOT NULL CHECK(status IN ('pass','fail','blocked','not tested')), notes TEXT,
          PRIMARY KEY(session_id,test_id));
        CREATE TABLE bugs(id TEXT PRIMARY KEY, title TEXT NOT NULL, description TEXT NOT NULL, system TEXT NOT NULL,
          first_revision TEXT NOT NULL, latest_revision TEXT NOT NULL, severity TEXT NOT NULL,
          reproduction TEXT NOT NULL, expected TEXT NOT NULL, actual TEXT NOT NULL, status TEXT NOT NULL,
          test_id TEXT REFERENCES tests(id));
        PRAGMA user_version=1;''')
        db.execute('INSERT INTO revisions(version,created_at) VALUES (?,?)', ('0.01', now()))
        db.executemany('INSERT INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for case in json.loads(CATALOG.read_text(encoding='utf-8')):
            db.execute('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)',
                       (case['id'], case['native_function'] + ': investigate native behavior', 'not investigated'))
        known = [('BED-001','Bed entry selects wrong half','beds','bed-entry'),
                 ('BED-002','Bed exit can clip or teleport','beds','bed-exit'),
                 ('HNW-001','Gyroid interaction, dance and sound fail','gyroids','gyroid-switch'),
                 ('INST-001','Outdoor instrument playback fails','instruments','instrument-play'),
                 ('BOX-001','Outdoor music box behavior fails','music boxes','music-box')]
        for ident,title,system,test in known:
            db.execute('''INSERT INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                       (ident,title,'Reported in prior private builds',system,'0.01','0.01','high',
                        'Place outdoors and perform the named interaction','Match vanilla indoor behavior',
                        'Reported failure; v0.01 needs consolidated QC','Open',test))
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 1:
        db.execute('ALTER TABLE sessions ADD COLUMN build_id TEXT')
        db.execute('PRAGMA user_version=2')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 2:
        for ident,title,system,test in (
            ('INST-001','Outdoor instrument playback fails','instruments','instrument-play'),
            ('BOX-001','Outdoor music box behavior fails','music boxes','music-box')):
            db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                       (ident,title,'Reported in local v0.01 gameplay QC',
                        system,'0.01','0.01','high','Interact outdoors with a supported item',
                        'Match the corresponding indoor behavior','Gameplay failure reported; details pending',
                        'Open',test))
        db.execute('PRAGMA user_version=3')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] in (3,4):
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        db.execute('PRAGMA user_version=5')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 5:
        for filename in ('items.json','sounds.json'):
            for entry in json.loads((ROOT/'qc'/filename).read_text(encoding='utf-8')):
                title=entry.get('name',entry.get('native_identifier',''))
                db.execute('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)',
                           (entry['id'],title,'not tested'))
        db.execute('PRAGMA user_version=6')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 6:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,evidence in CASES:
            db.execute('UPDATE tests SET title=? WHERE id=?',(title,ident))
        db.execute('PRAGMA user_version=7')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 7:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,evidence in CASES:
            db.execute('UPDATE tests SET title=? WHERE id=?',(title,ident))
        db.execute('PRAGMA user_version=8')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 8:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,evidence in CASES:
            db.execute('UPDATE tests SET title=? WHERE id=?',(title,ident))
        db.execute('PRAGMA user_version=9')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 9:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        db.execute('PRAGMA user_version=10')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 10:
        for ident,title,system,test,description,expected,actual in (
            ('CANNON-FLIGHT-001','Outdoor Bullet Bill flight ends early','cannon','cannon-flight',
             'User report: Bullet Bill disappears after about one second instead of completing its off-screen flight.',
             'Bullet Bill completes its native flight off screen and resets so the cannon can fire again.',
             'The owned outdoor cannon terrain-boundary call is adapted, and the actor is pinned during native ON flight. Packaged PowerPC lifetime/culling tests pass; visual gameplay QC pending.'),
            ('STORAGE-CLOSE-001','Closing storage teleports player; fresh boot can freeze','storage','storage-close-position',
             'User report: closing storage moves the player to the last bed/chair action position; a newly booted game can freeze.',
             'Closing storage leaves the player at the interaction point with finite coordinates and restores control.',
             'Snapshot analysis confirmed NaN in unused rest coordinates and the close-path fallthrough. Menu-anchor retention and inactive-rest guard implemented; gameplay QC pending.')):
            db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                       (ident,title,description,system,'0.01','0.01','high',
                        'Use the linked v0.01 QC case on the supplied save after a fresh boot.',
                        expected,
                        actual,'Fixed — awaiting QC',test))
        db.execute('PRAGMA user_version=11')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 11:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,evidence in CASES:
            db.execute('UPDATE tests SET title=?,evidence=? WHERE id=?',(title,evidence,ident))
        db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                   ('RIV-001','Duplicate Outdoor Furniture options shown in Dolphin',
                    'QC submission 6a2731ad-32fc-4307-8f65-6f06ca55a785 reported two disabled options.',
                    'Riivolution installer','0.01','0.01','medium',
                    'Install through the Dolphin Load/Riivolution folder and inspect the game patch options.',
                    'One Outdoor Furniture option appears with Enabled selected by default and one Disabled choice.',
                    'Installer now targets the nested scan folder and archives the duplicate root XML; automated installer test passes. Dolphin menu QC pending.',
                    'Fixed — awaiting QC','riivolution-options'))
        db.execute('PRAGMA user_version=12')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 12:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        db.execute('PRAGMA user_version=13')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 13:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,evidence in CASES:
            db.execute('UPDATE tests SET title=?,evidence=? WHERE id=?',(title,evidence,ident))
        db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                   ('INVENTORY-HANDOFF-001','Inventory transitions pause until B is pressed',
                    'User reports a several-second soft lock at inventory transitions. Both supplied menu snapshots have UI tag IDLE while the outdoor stereo owns the menu.',
                    'stereo menus','0.01','0.01','high',
                    'Insert media, confirm, return to catalog, cancel and eject; compare supplied menu slowdown snapshots.',
                    'Inventory transitions complete promptly with hidden HUD and continuous interaction ownership.',
                    'A furniture-owned canOpenTab guard retains native UI hidden state across handoffs; original native behavior remains outside ownership. Gameplay QC pending.',
                    'Implemented; awaiting gameplay QC','inventory-handoff-latency'))
        for identifiers,actual in (
            (('BED-001','BED-002','ROLL-001'), 'Original player states now own bed entry, roll, rejection and exit init/execute/end. Only BED_WAIT world lookup and the active bed callback predicate are adapted. Supplied recordings remain evidence of the old failure; new gameplay QC pending.'),
            (('STORAGE-ANM-001',), 'Original CHEST_OPEN/WAIT/CLOSE states own the player animation. Close initializes REVERSE_ONCE at the final frame and native executeChestClose returns to idle only when stopped. PowerPC and adapter checks pass; gameplay QC pending.'),
            (('STEREO-TRANSFER-001',), 'Native UI tab reopening is blocked only during furniture menu ownership; catalog/picker handoffs retain the original native transaction path. Supplied snapshots explain the UI ownership mismatch; inventory duplication remains unconfirmed. Gameplay QC pending.')):
            for ident in identifiers:
                db.execute('UPDATE bugs SET actual=?,status=? WHERE id=?',(actual,'Implemented; awaiting gameplay QC',ident))
        db.execute('PRAGMA user_version=14')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 14:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,evidence in CASES:
            db.execute('UPDATE tests SET title=?,evidence=? WHERE id=?',(title,evidence,ident))
        db.execute('PRAGMA user_version=15')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 15:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                   ('STEREO-STATE-001','A second stereo cannot retain its song when state records are full',
                    'Paired supplied stereo snapshots contain 128 occupied interaction-state records; the working stereo has a song record, while the failing stereo has none. Default native switch records exhaust the table.',
                    'stereo state','0.01','0.01','high',
                    'In a crowded town, select a song on a stereo without a pre-existing interaction record, then reopen the menu.',
                    'The stereo retains its selection and plays spatially; other sources and changed furniture states remain intact.',
                    'New state allocation can reclaim records matching native BITM defaults. Songs (including stopped selections), rotations, altered switches and unknown metadata remain protected. The prior package fails the new PowerPC reproduction; gameplay QC pending.',
                    'Implemented; awaiting gameplay QC','stereo-state-pressure'))
        db.execute('PRAGMA user_version=16')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 16:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,evidence in CASES:
            if ident in ('STREAM-003','viewport-center','viewport-memory-pressure'):
                db.execute('UPDATE tests SET title=?,evidence=? WHERE id=?',(title,evidence,ident))
        db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                   ('VIEWPORT-001','Edge gyroids occupy resources while central furniture is missing',
                    'Supplied NOT RENDERING CLOSE TO PLAYER snapshot has 28 native actors and 30 model resources, all gyroids; 111 other instances remain pending. The 64-actor cap is not reached.',
                    'furniture streaming','0.01','0.01','high',
                    'Visit the crowded area represented by the supplied snapshot, then move across its viewport.',
                    'Screen-center furniture and furniture touching the player receive resources before unpinned edge objects, regardless of furniture type.',
                    'Shared native projection/contact priority now drives actor admission and model resource eviction. Lower-priority visible resources can yield under allocation pressure, retiring their actors without freeing reservations prematurely. Automated regressions pass; gameplay QC pending.',
                    'Implemented; awaiting gameplay QC','viewport-center'))
        db.execute('PRAGMA user_version=17')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 17:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                   ('CHAIR-SOUND-001','Froggy chair sit/stand sounds missing outdoors',
                    'Owner reports silent froggy chair. The retained chair adapter requested movement group 145 when chair sounds were unavailable, while seats do not pass through native actor sound preparation.',
                    'chair audio','0.01','0.01','high',
                    'Sit on and stand from an outdoor froggy chair after a fresh boot.',
                    'Play the native BITM sit and stand sounds once per corresponding action.',
                    'Chair entry/updates now prepare the native BITM sound profile through the selective RSAR loader. Delayed cues retry and clear after successful dispatch; movement group loading and chair positioning remain unchanged. Host cue and packaged PowerPC resource tests cover the correction; audible gameplay QC pending.',
                    'Implemented; awaiting gameplay QC','froggy-chair-sound'))
        db.execute('PRAGMA user_version=18')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 18:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                   ('FURNITURE-ANIMATION-001','Outdoor placement and pickup lack furniture transitions',
                    'Owner requests placement and pickup animations before public release.',
                    'furniture transactions','0.01','0.01','high',
                    'Place and pick up furniture, including actor-capacity model-only cases and duplicate items.',
                    'Furniture visibly appears and shrinks with the native transaction and player pickup sequence; no item loss, duplicate actors or premature slot release.',
                    'Successful field-task changes now dispatch original native APPEAR/REMOVE states where an actor is available. Model-only furniture has a 15-update scale adapter. Native field flight/player pickup remain in use; actor removal retains its reservation until destructor completion. Automated tests pass; visual gameplay QC pending.',
                    'Implemented; awaiting gameplay QC','furniture-pickup-animation'))
        db.execute('PRAGMA user_version=19')
        db.commit()
    if db.execute('PRAGMA user_version').fetchone()[0] == 19:
        db.executemany('INSERT OR IGNORE INTO tests(id,title,evidence) VALUES (?,?,?)', CASES)
        for ident,title,system,test,actual in (
            ('PICKUP-TARGET-001','Furniture pickup is difficult; placed items show dropped-item labels','pickup','indoor-pickup-target',
             'Indoor native direction/reach/pass checks now select full-world furniture anchors before the safe native inventory request. The town bubble call is scoped to placed furniture; pass-through A grabs are blocked while Y pickup remains. Packaged PowerPC checks pass; gameplay QC pending.'),
            ('INITIAL-ROTATION-001','New outdoor furniture ignores player-facing rotation','placement orientation','initial-rotation',
             'Native opposite-facing direction and rotation fallback order now drive rotated preflight. Owner authorized storing rotation in item IDs: a ROT1 v2 bank flag identifies the encoding, legacy rotations migrate, and a dynamic canonical item map retains rotations independently of the 128 interaction records. Tests cover all directions, blocked rectangles, moves, migration and song preservation; gameplay QC pending.')):
            db.execute('''INSERT OR IGNORE INTO bugs VALUES (?,?,?,?,?,?,?,?,?,?,?,?)''',
                       (ident,title,'Reported by owner during private v0.01 development',system,'0.01','0.01','high',
                        'Use the linked QC case with the current installed patch after a fresh boot.',
                        'Match native indoor selection/orientation while preserving existing items and interactions.',actual,
                        'Implemented; awaiting gameplay QC',test))
        db.execute('PRAGMA user_version=20')
        db.commit()
    for entry in json.loads(CATALOG.read_text(encoding='utf-8')):
        db.execute('UPDATE tests SET title=? WHERE id=?',
                   (entry['native_function']+' / '+entry.get('actor_class','unresolved')+' / '+entry.get('native_bridge','not investigated'), entry['id']))
    db.commit()
    return db


def rows(db, sql, args=()):
    return [dict(row) for row in db.execute(sql, args)]


def builds():
    return json.loads(BUILD_MANIFEST.read_text(encoding='utf-8')) if BUILD_MANIFEST.is_file() else []


def submit(db, payload):
    """Validate and persist one gameplay report with its build context."""
    version = payload['version']
    if not db.execute('SELECT 1 FROM revisions WHERE version=?', (version,)).fetchone():
        raise ValueError('Unknown revision')
    tester = str(payload.get('tester') or 'Anonymous').strip() or 'Anonymous'
    platform = str(payload['platform']).strip()
    if platform not in ('Dolphin', 'Wii'):
        raise ValueError('Platform must be Dolphin or Wii')
    results = payload['results']
    if not isinstance(results, dict) or not results:
        raise ValueError('At least one test result is required')
    build_id = payload.get('build_id')
    if build_id and not any(b['build_id'] == build_id and b['version'] == version for b in builds()):
        raise ValueError('Unknown local build ID')
    ident = str(uuid.uuid4())
    with db:
        db.execute('''INSERT INTO sessions
          (id,version,tester,platform,dolphin_version,region,game_revision,hardware,notes,created_at)
          VALUES (?,?,?,?,?,?,?,?,?,?)''',
                   (ident,version,tester,platform,payload.get('dolphin_version'),payload.get('region','RUUE01'),
                    payload.get('game_revision','Rev 0'),payload.get('hardware'),payload.get('notes'),now()))
        for test_id, result in results.items():
            status = result['status'] if isinstance(result, dict) else result
            notes = result.get('notes') if isinstance(result, dict) else None
            db.execute('INSERT INTO results VALUES (?,?,?,?)', (ident,test_id,status,notes))
        db.execute('UPDATE sessions SET build_id=? WHERE id=?', (build_id,ident))
    return ident


def compare(db, old, new):
    """Summarize reports for two builds without treating missing reports as passes."""
    observed = rows(db, '''SELECT s.version,s.tester,s.platform,s.dolphin_version,s.region,s.game_revision,
      r.test_id,r.status,s.created_at FROM results r JOIN sessions s ON s.id=r.session_id
      WHERE s.version IN (?,?) ORDER BY s.created_at''', (old,new))
    by_context = {}
    for result in observed:
        context = (result['tester'],result['platform'],result['dolphin_version'],
                   result['region'],result['game_revision'],result['test_id'])
        by_context.setdefault(context,{})[result['version']] = result['status']
    output = []
    for context, states in sorted(by_context.items(), key=lambda item: str(item[0])):
        before, after = states.get(old), states.get(new)
        output.append({'tester':context[0], 'platform':context[1], 'dolphin_version':context[2],
                       'region':context[3], 'game_revision':context[4], 'test_id':context[5],
                       'old_status':before, 'new_status':after,
                       'change':('regression' if before == 'pass' and after == 'fail' else
                                 'verified improvement' if before == 'fail' and after == 'pass' else
                                 'persistent failure' if before == after == 'fail' else
                                 'verification pending' if after is None else 'unchanged or mixed')})
    return output


def test_row(test):
    """Format one catalog test with its most recent submitted result."""
    ident = html.escape(test['id'], quote=True)
    title = html.escape(test['title'])
    evidence = html.escape(test['evidence'])
    return (f'<div class="test"><div class="test-copy"><strong>{title}</strong>'
            f'<span class="test-meta">{ident} · {evidence}</span></div>'
            f'<select name="{ident}" aria-label="Result for {title}">'
            '<option value="not tested">Not tested</option><option value="pass">Pass</option>'
            '<option value="fail">Fail</option><option value="blocked">Blocked</option></select>'
            f'<div class="test-detail"><p class="expected"><strong>Expected result:</strong> {html.escape(test.get("expected",test["title"]))}</p>'
            f'<label>Reason failed / observed result<textarea name="reason:{ident}" rows="2" '
            f'placeholder="Expected: {html.escape(test.get("expected",test["title"]),quote=True)}&#10;Observed: "></textarea></label></div></div>')


def home_page(db):
    """Render current build information, regression tests, and recent submissions."""
    tests = rows(db, 'SELECT * FROM tests ORDER BY id')
    catalog={entry['id']:entry for entry in json.loads(CATALOG.read_text(encoding='utf-8'))}
    items={entry['id']:entry for entry in json.loads((ROOT/'qc/items.json').read_text(encoding='utf-8'))}
    for test in tests:
        if test['id'] in catalog:test['expected']=catalog[test['id']]['expected']
        elif test['id'] in items:
            entry=items[test['id']];behavior=catalog.get(entry['behavior_id'],{})
            test['expected']=entry['name']+': correct model/footprint and vanilla indoor interaction, animation and sound. '+behavior.get('expected','')
        elif test['id'].startswith('ftr-sfx-'):
            test['expected']='Native '+test['title']+' at the matching interaction/frame; correct looping, stopping and cleanup when unloaded.'
    core_order = {case[0]: index for index, case in enumerate(CASES)}
    core = ''.join(test_row(t) for t in sorted(
        (t for t in tests if not t['id'].startswith(('ftr-','item-'))),
        key=lambda t: core_order.get(t['id'], len(CASES))))
    native = ''.join(test_row(t) for t in tests if t['id'].startswith('ftr-') and not t['id'].startswith('ftr-sfx-'))
    items = ''.join(test_row(t) for t in tests if t['id'].startswith('item-'))
    sounds = ''.join(test_row(t) for t in tests if t['id'].startswith('ftr-sfx-'))
    available = [b for b in builds() if b['version'] == VERSION]
    selected = max(available, key=lambda b: b['built_at_utc']) if available else None
    build_label = html.escape(selected.get('build_label',selected['build_id'])) if selected else 'No local source build registered'
    build_key = html.escape(selected['build_id']) if selected else ''
    build_input = f'<input type="hidden" name="build_id" value="{build_key}">' if selected else ''
    return ('''<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Outdoor Furniture QC</title><link rel="stylesheet" href="/style.css"></head><body>
<header class="hero"><div class="wrap"><div class="eyebrow">ACCF / TEST WORKSPACE</div>
<h1>Outdoor Furniture <span>QC</span></h1>
<p>Record what happened in the game. Source checks and historical results do not count as a pass for this session.</p>
<div class="hero-facts"><span>RUUE01 · Rev 0</span><span>Public version v''' + html.escape(VERSION) +
'''</span><span>Local build: ''' + build_label + '''</span></div></div></header>
<main class="wrap"><form method="post" action="/submit">''' + build_input + '''
<section class="panel"><div class="section-head"><div><span class="kicker">01 / SESSION</span>
<h2>Testing setup</h2></div><p>Results stay on this computer.</p></div>
<div class="fields"><label>Platform<select name="platform"><option>Dolphin</option><option>Wii</option></select></label>
<label>Dolphin version<input name="dolphin_version" placeholder="If known"></label>
<label>Game region<input name="region" value="RUUE01" required></label>
<label>Game revision<input name="game_revision" value="Rev 0" required></label></div>
<label class="notes-label">Session notes<textarea name="notes" rows="3" placeholder="Setup, save state, or anything that affected the results"></textarea></label></section>
<section class="panel"><div class="section-head"><div><span class="kicker">02 / GAMEPLAY</span>
<h2>Core checklist</h2></div><p>Select a result for each test you performed. Leave the rest as Not tested.</p></div>
<div class="test-list">''' + core + '''</div></section>
<details class="panel native-panel"><summary><span><span class="kicker">03 / CATALOG</span><strong>Native furniture functions</strong>
<small>65 function records · open when you test a specific type</small></span><span class="expand">Expand</span></summary>
<div class="test-list">''' + native + '''</div></details>
<details class="panel"><summary>Individual item coverage</summary><div class="test-list">''' + items + '''</div></details>
<details class="panel"><summary>Native sound profile coverage</summary><div class="test-list">''' + sounds + '''</div></details>
<div class="submit-bar"><p>Submitting saves this session to the local QC database.</p>
<button type="submit">Save QC session <span aria-hidden="true">→</span></button></div></form>
<footer><a href="/api/bugs">Known bugs</a><a href="/api/submissions">Submissions</a>
<a href="/api/catalog">Compatibility catalog</a></footer></main></body></html>''')


class Handler(BaseHTTPRequestHandler):
    def reply(self, status, data, content_type='application/json'):
        body = (json.dumps(data, indent=2) if content_type == 'application/json' else data).encode('utf-8')
        self.send_response(status)
        self.send_header('Content-Type', content_type + '; charset=utf-8')
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = urlparse(self.path).path
        if path == '/style.css':
            return self.reply(200, STYLE.read_text(encoding='utf-8'), 'text/css')
        with closing(connect()) as db:
            if path == '/api/revisions': data = rows(db, 'SELECT * FROM revisions ORDER BY version DESC')
            elif path == '/api/builds': data = builds()
            elif path == '/api/tests': data = rows(db, 'SELECT * FROM tests ORDER BY id')
            elif path == '/api/bugs': data = rows(db, 'SELECT * FROM bugs ORDER BY id')
            elif path == '/api/submissions': data = rows(db, 'SELECT * FROM sessions ORDER BY created_at DESC')
            elif path == '/api/catalog': data = json.loads(CATALOG.read_text(encoding='utf-8'))
            elif path == '/api/items': data = json.loads((ROOT/'qc/items.json').read_text(encoding='utf-8'))
            elif path == '/api/sounds': data = json.loads((ROOT/'qc/sounds.json').read_text(encoding='utf-8'))
            elif path == '/':
                return self.reply(200, home_page(db), 'text/html')
            else: return self.reply(404, {'error':'not found'})
        self.reply(200, data)

    def do_POST(self):
        path = urlparse(self.path).path
        length = int(self.headers.get('Content-Length','0'))
        if length > 1_000_000: return self.reply(413, {'error':'submission too large'})
        raw = self.rfile.read(length)
        try:
            if path == '/submit':
                from urllib.parse import parse_qs
                form = {k:v[0] for k,v in parse_qs(raw.decode('utf-8')).items()}
                ids = {row['id'] for filename in ('catalog.json','items.json','sounds.json') for row in json.loads((ROOT/'qc'/filename).read_text(encoding='utf-8'))} | {x[0] for x in CASES}
                payload = {k:form.get(k) for k in ('tester','platform','dolphin_version','region','game_revision','notes','build_id')}
                payload['version'] = VERSION
                payload['results'] = {k:{'status':v,'notes':form.get('reason:'+k) or None} for k,v in form.items() if k in ids}
            elif path == '/api/submissions': payload = json.loads(raw)
            else: return self.reply(404, {'error':'not found'})
            with closing(connect()) as db: ident = submit(db,payload)
            if path == '/submit': return self.reply(201, '<link rel="stylesheet" href="/style.css"><main class="wrap success panel"><span class="kicker">QC SESSION SAVED</span><h1>Thank you.</h1><p>Submission ID: <code>'+html.escape(ident)+'</code></p><a class="back" href="/">Start another session →</a></main>', 'text/html')
            self.reply(201, {'session_id':ident})
        except (ValueError,KeyError,sqlite3.IntegrityError,json.JSONDecodeError) as exc:
            self.reply(400, {'error':str(exc)})


def main():
    """Start the local portal or handle a machine-readable command."""
    p=argparse.ArgumentParser(description=__doc__)
    sub=p.add_subparsers(dest='command',required=True)
    sub.add_parser('serve').add_argument('--port',type=int,default=8765)
    sub.add_parser('revisions');sub.add_parser('latest');sub.add_parser('bugs');sub.add_parser('regressions')
    for command in ('results','failures'):
        sub.add_parser(command).add_argument('--version',default=VERSION)
    c=sub.add_parser('compare');c.add_argument('old');c.add_argument('new')
    sub.add_parser('export').add_argument('--format',choices=('json','markdown','text'),default='json')
    a=p.parse_args()
    if a.command=='serve':
        connect().close()
        print(f'QC portal: http://127.0.0.1:{a.port}/',flush=True)
        ThreadingHTTPServer(('127.0.0.1',a.port),Handler).serve_forever()
        return
    with closing(connect()) as db:
        if a.command=='revisions': data=rows(db,'SELECT * FROM revisions ORDER BY version DESC')
        elif a.command=='latest': data=rows(db,'SELECT * FROM sessions ORDER BY created_at DESC LIMIT 1')
        elif a.command=='bugs': data=rows(db,'SELECT * FROM bugs ORDER BY id')
        elif a.command=='regressions': data=[r for r in compare(db,'0.01',VERSION) if r['change']=='regression']
        elif a.command=='compare': data=compare(db,a.old,a.new)
        elif a.command in ('results','failures'):
            sql='SELECT s.id session_id,s.build_id,s.tester,s.platform,r.test_id,r.status,r.notes FROM results r JOIN sessions s ON s.id=r.session_id WHERE s.version=?'
            if a.command=='failures': sql += " AND r.status='fail'"
            data=rows(db,sql+' ORDER BY s.created_at DESC,r.test_id',(a.version,))
        else: data={'revisions':rows(db,'SELECT * FROM revisions'),'tests':rows(db,'SELECT * FROM tests'),
                    'sessions':rows(db,'SELECT * FROM sessions'),'results':rows(db,'SELECT * FROM results'),
                    'bugs':rows(db,'SELECT * FROM bugs')}
    if getattr(a,'format','json')=='markdown':
        print('```json\n'+json.dumps(data,indent=2)+'\n```')
    elif getattr(a,'format','json')=='text': print(str(data))
    else: print(json.dumps(data,indent=2))


if __name__=='__main__': main()
