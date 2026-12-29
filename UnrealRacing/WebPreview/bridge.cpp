// Thin C interface over the shared game core for the browser preview.
#include "../Source/ApexGT/Core/ApexGame.h"
#include "../Source/ApexGT/Core/ApexMesh.h"
#include "../Source/ApexGT/Core/ApexShowroom.h"
#include "../Source/ApexGT/Core/ApexHub.h"
#include "../Source/ApexGT/Core/ApexSynth.h"
#include <emscripten/emscripten.h>
using namespace apex;

static Session g;
static CarLook look;
static Garage garage = [] { Garage q; q.cash = 2000; return q; }();
static Wardrobe closet; static Outfit trial; static FaceScan scan; static Hub hub; // trial: what is being tried on, worn or not
static std::vector<Mesh> meshes;
static std::vector<float> buf, hud, xf, audio;
static CarSynth synth(48000);
static SynthTargets tone;
static double fps = 1 / 120.0, spare = 0;

extern "C" {
EMSCRIPTEN_KEEPALIVE void start(int map, int mode, int laps, double difficulty, double wet, int arcade, int manual)
{
	EventSetup e; e.map = map; e.mode = GameMode(mode); e.laps = laps; e.difficulty = difficulty; e.wetness = wet; e.arcade = arcade; e.manualGears = manual; e.look = look; e.garage = garage;
	g.begin(e); spare = 0;
}
EMSCRIPTEN_KEEPALIVE int optionCount() { return CarLook::OptionCount; }
EMSCRIPTEN_KEEPALIVE int choices(int o) { return CarLook::choices(o); }
EMSCRIPTEN_KEEPALIVE const char* optionName(int o) { return CarLook::optionName(o); }
EMSCRIPTEN_KEEPALIVE const char* choiceName(int o, int c) { return CarLook::choiceName(o, c); }
EMSCRIPTEN_KEEPALIVE int swatch(int o, int c) { return CarLook::swatch(o, c); }
EMSCRIPTEN_KEEPALIVE void setLook(int o, int c) { look.set(o, c); }
/** car -1 is the garage car, otherwise a car in the current event. */
EMSCRIPTEN_KEEPALIVE int getLook(int car, int o) { return (car < 0 ? look : g.cars[size_t(car)].look).pick[o]; }
EMSCRIPTEN_KEEPALIVE const char* carBlurb(int i) { return carModel(i).blurb; }
/** 0 mass kg, 1 power, 2 grip, 3 drag area. */
EMSCRIPTEN_KEEPALIVE double carStat(int i, int k) { const CarModel& m = carModel(i); return k == 0 ? m.mass : k == 1 ? m.power : k == 2 ? m.grip : m.cdA; }
EMSCRIPTEN_KEEPALIVE int partCount() { return Garage::PartCount; }
EMSCRIPTEN_KEEPALIVE const char* partName(int p) { return Garage::partName(p); }
EMSCRIPTEN_KEEPALIVE int partLevel(int p) { return garage.level[p]; }
EMSCRIPTEN_KEEPALIVE int partPrice(int p) { return garage.price(p); }
EMSCRIPTEN_KEEPALIVE int buyPart(int p) { return garage.buy(p); }
EMSCRIPTEN_KEEPALIVE void setPart(int p, int l) { garage.level[p] = l < 0 ? 0 : l > 3 ? 3 : l; }
EMSCRIPTEN_KEEPALIVE int getCash() { return garage.cash; }
EMSCRIPTEN_KEEPALIVE void setCash(int c) { garage.cash = c; }
/** Car layout: 0 wheelbase, 1 front axle, 2 rear axle, 3-5 steering wheel hub, 6 its rake, 7-9 driver's eye (x, up, right), 10 trim and 11 dial colour, 12 nose, 13 tail. */
EMSCRIPTEN_KEEPALIVE double carFit(int i, int k)
{
	const VehicleParams p = chassis(i); const Vec3 h = CarMesh::hub(i, p.cgHeight), e = CarMesh::eye(i, p.cgHeight); const CarModel& m = carModel(i);
	const double v[] = {p.wheelbase, p.cgToFront(), -p.cgToRear(), h.x, h.z, h.y, Cabin::kRake, e.x, e.z, e.y, double(m.trim), double(m.dial), CarMesh::shape(i).nose, CarMesh::shape(i).tail};
	return v[k];
}
// ---- The hub: outfits, shops, walking and mini-games ----

EMSCRIPTEN_KEEPALIVE int wearCount() { return Outfit::OptionCount; }
EMSCRIPTEN_KEEPALIVE int wearChoices(int o) { return Outfit::choices(o); }
EMSCRIPTEN_KEEPALIVE const char* wearName(int o) { return Outfit::optionName(o); }
EMSCRIPTEN_KEEPALIVE const char* wearChoice(int o, int c) { return Outfit::choiceName(o, c); }
EMSCRIPTEN_KEEPALIVE int wearSwatch(int o, int c) { return Outfit::swatch(o, c); }
EMSCRIPTEN_KEEPALIVE int wearPrice(int o, int c) { return Wardrobe::price(o, c); }
EMSCRIPTEN_KEEPALIVE int wearOwned(int o, int c) { return closet.owns(o, c); }
EMSCRIPTEN_KEEPALIVE int getWorn(int o) { return closet.worn[o]; }
EMSCRIPTEN_KEEPALIVE int getTrial(int o) { return trial[o]; }
/** Try something on. It is kept only if owned. */
EMSCRIPTEN_KEEPALIVE int tryOn(int o, int c) { trial.set(o, c); return closet.wear(o, trial[o]); }
EMSCRIPTEN_KEEPALIVE void undress() { trial = closet.worn; }
EMSCRIPTEN_KEEPALIVE int buyWear(int o, int c) { const int ok = closet.buy(o, c, garage.cash); if (ok) trial.set(o, c); return ok; }
EMSCRIPTEN_KEEPALIVE int ownedMask(int o) { return int(closet.owned[o]); }
EMSCRIPTEN_KEEPALIVE void setOwnedMask(int o, int bits) { closet.owned[o] = uint32_t(bits); }
EMSCRIPTEN_KEEPALIVE int getBoost() { return closet.boost; }
EMSCRIPTEN_KEEPALIVE void setBoost(int b) { closet.boost = b < 0 ? 0 : b > 25 ? 25 : b; }
EMSCRIPTEN_KEEPALIVE int payout(int reward) { return closet.payout(reward); }
/** Colour of a material on: -1 the player, 0.. people, 100.. strollers. -1 means keep the material's own. */
EMSCRIPTEN_KEEPALIVE int wearColour(int who, int m) { if (who < 0 && scan.on && Mat(m) == Mat::Skin) return scan.tone; return (who < 0 ? trial : who < 100 ? Hub::people()[size_t(who)].look : Hub::walker(who - 100)).colour(Mat(m)); }
EMSCRIPTEN_KEEPALIVE int wearFabric(int who, int m) { return (who < 0 ? trial : who < 100 ? Hub::people()[size_t(who)].look : Hub::walker(who - 100)).fabric(Mat(m)); }
EMSCRIPTEN_KEEPALIVE int shapeKey(int p) { return Avatar::shapeKey(trial, p); }
/** Face scan: fill in 68 x, y pairs (fractions of a square photo), then fit. 0 good, 1 not a face, 2 turned away. */
EMSCRIPTEN_KEEPALIVE float* scanPoints(int read) { if (read) { buf.assign(scan.photo.begin(), scan.photo.end()); } else buf.assign(scan.photo.size(), 0); return buf.data(); }
EMSCRIPTEN_KEEPALIVE int scanFit(int skinTone) { for (size_t i = 0; i < scan.photo.size(); ++i) scan.photo[i] = buf[i]; scan.tone = skinTone; return int(Avatar::fitScan(scan)); }
EMSCRIPTEN_KEEPALIVE void scanTone(int skinTone) { scan.tone = skinTone; }
EMSCRIPTEN_KEEPALIVE void scanOff() { scan.on = false; }
EMSCRIPTEN_KEEPALIVE int scanOn() { return scan.on; }
/** count, then x, y pairs round the usable part of the photo */
EMSCRIPTEN_KEEPALIVE float* scanOutline() { const std::vector<double> o = scan.outline(); buf.assign(1, float(o.size() / 2)); buf.insert(buf.end(), o.begin(), o.end()); return buf.data(); }
EMSCRIPTEN_KEEPALIVE const char* scanHeader() { static std::string s; s = scan.write(); return s.c_str(); }
EMSCRIPTEN_KEEPALIVE int peopleCount() { return int(Hub::people().size()); }
EMSCRIPTEN_KEEPALIVE int walkerCount() { return Hub::kWalkers; }
EMSCRIPTEN_KEEPALIVE double person(int i, int k) { const Hub::Person& p = Hub::people()[size_t(i)]; return k == 0 ? p.x : k == 1 ? p.y : p.yaw; }
EMSCRIPTEN_KEEPALIVE const char* spotName(int s) { return Hub::place(s).name; }
EMSCRIPTEN_KEEPALIVE const char* spotAction(int s) { return Hub::place(s).action; }
EMSCRIPTEN_KEEPALIVE int drinkCount() { return Hub::kDrinks; }
EMSCRIPTEN_KEEPALIVE const char* drinkText(int i, int note) { return note ? Hub::drink(i).note : Hub::drink(i).name; }
EMSCRIPTEN_KEEPALIVE int drinkInfo(int i, int k) { return k ? Hub::drink(i).boost : Hub::drink(i).price; }
EMSCRIPTEN_KEEPALIVE int orderDrink(int i) { return Hub::order(i, closet, garage.cash); }
/** Lamps: x up right colour power, five numbers each, after a count. */
EMSCRIPTEN_KEEPALIVE float* hubLights() { buf.assign(1, float(Hub::lights().size())); for (const auto& l : Hub::lights()) for (double f : {l.at.x, l.at.z, l.at.y, double(l.colour), l.power}) buf.push_back(float(f)); return buf.data(); }
EMSCRIPTEN_KEEPALIVE void hubTick(double dt, double ahead, double right, int run) { hub.update(dt, ahead, right, run != 0, garage.cash); }
EMSCRIPTEN_KEEPALIVE void hubUse(int s) { hub.use(s); }
EMSCRIPTEN_KEEPALIVE void hubLeave() { hub.leave(); }
EMSCRIPTEN_KEEPALIVE void hubPlace(double x, double y, double yaw) { hub.x = x; hub.y = y; hub.yaw = hub.camYaw = yaw; }
EMSCRIPTEN_KEEPALIVE void hubEmote(int a) { hub.emote(a); }
EMSCRIPTEN_KEEPALIVE void hubLook(double yaw, double pitch) { hub.look(yaw, pitch); }
EMSCRIPTEN_KEEPALIVE void hubZoom(double z) { hub.zoom = clampd(hub.zoom * z, .35, 1.25); hub.camDistance = clampd(hub.camDistance * z, 2.0, 6.0); }
/** The one button of a mini-game: pay and start, or react / throw. */
EMSCRIPTEN_KEEPALIVE int hubAct()
{
	if (hub.busy == Hub::Arcade) { if (hub.lights3.state == ReactionGame::Staging || hub.lights3.state == ReactionGame::Go) { hub.lights3.press(garage.cash); return 1; } return hub.lights3.start(garage.cash, hub.dice.next01()); }
	if (hub.busy == Hub::Court) { if (hub.hoop.state == HoopGame::Aim) { hub.hoop.release(); return 1; } return hub.hoop.start(garage.cash); }
	return 0;
}
/** near, busy, player x, up, right, yaw, eye xyz, target xyz, fov, ball xyz, then 16.. reaction (state, ambers, time, prize, foul), 21.. hoop (state, shot, made, prize, needle, band, scored, ideal). */
EMSCRIPTEN_KEEPALIVE float* hubState(double dt)
{
	const Hub::View v = hub.view(dt); const Vec3 b = hub.ball(); const ReactionGame& r = hub.lights3; const HoopGame& h = hub.hoop; buf.clear();
	for (double f : {double(hub.busy < 0 ? hub.nearest() : -1), double(hub.busy), hub.x, 0.0, hub.y, hub.yaw, v.at.x, v.at.z, v.at.y, v.target.x, v.target.z, v.target.y, v.fov, b.x, b.z, b.y,
		double(r.state), double(r.ambers()), r.time, double(r.prize), double(r.foul), double(h.state), double(h.shot), double(h.made), double(h.prize), h.state == HoopGame::Fly ? h.power : h.needle(), h.band(), double(h.scored), HoopGame::kIdeal}) buf.push_back(float(f));
	return buf.data();
}
/** Part transforms, position and quaternion, already placed in the hub. -1 the player, 0.. a stroller. */
EMSCRIPTEN_KEEPALIVE float* hubPose(int who)
{
	const Vec3 w = who < 0 ? Vec3(hub.x, hub.y, hub.yaw) : hub.walkerAt(who); const Quat turn = Quat::axisAngle({0, 0, 1}, w.z); buf.clear();
	for (const Joint& j : Avatar::pose(who < 0 ? trial : Hub::walker(who), who < 0 ? hub.motion() : hub.walkerMotion(who))) { const Vec3 p = Vec3(w.x, w.y, 0) + turn.rotate(j.at); const Quat q = turn * j.turn; for (double f : {p.x, p.z, p.y, -q.x, -q.z, -q.y, q.w}) buf.push_back(float(f)); }
	return buf.data();
}
static Mesh cabinOnly(const VehicleParams& p, int model) { Mesh m; CarMesh::cockpit(m, chassis(model).cgHeight + 0 * p.mass, model); m.finish(); return m; }
EMSCRIPTEN_KEEPALIVE double engineX(int model) { return CarParts::engine(model).x; }
EMSCRIPTEN_KEEPALIVE const char* engineName(int model) { return CarParts::engine(model).name; }
/** One car part: 0 body(model), 1 wing(model, kind), 2 kit(model, kind), 3 wheel(style, left), 4 caliper(-, left), 5 garage, 6 steering wheel(model),
    7 player part(part), 8 person(index), 9 stroller part(index, part), 10 hub, 11 basketball,
    12 running gear(model), 13 engine(model), 14 engine internals(model), 15 body without its cabin(model), 16 cabin(model). */
EMSCRIPTEN_KEEPALIVE int buildPart(int what, int a, int b)
{
	const VehicleParams p; meshes.clear();
	meshes.push_back(what == 0 ? CarMesh::body(p, a) : what == 1 ? CarMesh::wing(p, a, b) : what == 2 ? CarMesh::kit(p, a, b) : what == 3 ? CarMesh::wheel(p, b != 0, a) : what == 4 ? CarMesh::caliper(b != 0) : what == 6 ? CarMesh::steering(a) : what == 7 ? Avatar::part(trial, a, 1, &scan) : what == 8 ? Hub::standing(a) : what == 9 ? Avatar::part(Hub::walker(a), b, .6) : what == 10 ? Hub::place() : what == 11 ? Hub::ballMesh() : what == 12 ? CarParts::chassis(CarMesh::partsFit(p, a), a) : what == 13 ? CarParts::motor(CarMesh::partsFit(p, a), a) : what == 14 ? CarParts::internals(CarMesh::partsFit(p, a), a) : what == 15 ? CarMesh::body(p, a, false) : what == 16 ? cabinOnly(p, a) : Showroom::room());
	return 1;
}
/** The circuit. Returns the number of chunks. */
EMSCRIPTEN_KEEPALIVE int buildTrack()
{
	meshes.clear();
	{
		const Track& t = g.track; const TrackMesh m(t);
		for (int i = 0; i < t.count(); i += 100) { const int to = std::min(i + 100, t.count()); meshes.push_back(m.roadChunk(i, to)); meshes.push_back(m.detailChunk(i, to)); }
		meshes.push_back(m.landmarks()); meshes.push_back(m.crowd()); meshes.push_back(m.scenery(7));
		double x0, y0, x1, y1; m.bounds(420, x0, y0, x1, y1);
		meshes.push_back(m.terrain(x0, y0, int((x1 - x0) / 10), int((y1 - y0) / 10), 10));
	}
	return int(meshes.size());
}
EMSCRIPTEN_KEEPALIVE float* roadPoint(double s, double y) { const Vec3 p = g.track.pointAt(s, y); buf.assign({float(p.x), float(p.z), float(p.y)}); return buf.data(); }
EMSCRIPTEN_KEEPALIVE void buildTuft() { meshes.clear(); meshes.push_back(TrackMesh::grassTuft(5)); }
/** count, then x y z yaw scale node per tuft */
EMSCRIPTEN_KEEPALIVE float* grass() { buf.assign(1, 0); for (const auto& q : TrackMesh(g.track).grassSpots(3)) for (double f : {q.pos.x, q.pos.z, q.pos.y, q.yaw, q.scale, double(q.node)}) buf.push_back(float(f)); buf[0] = float((buf.size() - 1) / 6); return buf.data(); }
EMSCRIPTEN_KEEPALIVE void buildPlant(int kind, int lod) { meshes.clear(); meshes.push_back(TrackMesh::plant(kind, lod != 0)); }
/** count, then x y z yaw scale kind per plant */
EMSCRIPTEN_KEEPALIVE float* plants() { buf.assign(1, 0); for (const auto& q : TrackMesh(g.track).plants(7)) for (double f : {q.at.pos.x, q.at.pos.z, q.at.pos.y, q.at.yaw, q.at.scale, double(q.kind)}) buf.push_back(float(f)); buf[0] = float((buf.size() - 1) / 6); return buf.data(); }
EMSCRIPTEN_KEEPALIVE float* uvs(int c, int m) { const MeshPart& p = meshes[size_t(c)].part[m]; buf.assign(p.uv.begin(), p.uv.end()); return buf.data(); }
EMSCRIPTEN_KEEPALIVE int materials() { return kMatCount; }
EMSCRIPTEN_KEEPALIVE int vertexCount(int c, int m) { return int(meshes[size_t(c)].part[m].v.size()); }
EMSCRIPTEN_KEEPALIVE int indexCount(int c, int m) { return int(meshes[size_t(c)].part[m].idx.size()); }
/** Interleaved position + normal, already in Y-up right-handed axes. */
EMSCRIPTEN_KEEPALIVE float* vertices(int c, int m)
{
	const MeshPart& p = meshes[size_t(c)].part[m]; buf.clear();
	for (size_t i = 0; i < p.v.size(); ++i) for (float f : {float(p.v[i].x), float(p.v[i].z), float(p.v[i].y), float(p.n[i].x), float(p.n[i].z), float(p.n[i].y)}) buf.push_back(f);
	return buf.data();
}
EMSCRIPTEN_KEEPALIVE float* shades(int c, int m)
{
	const MeshPart& p = meshes[size_t(c)].part[m]; if (p.shade.empty()) return nullptr;
	buf.assign(p.shade.begin(), p.shade.end()); return buf.data();
}
EMSCRIPTEN_KEEPALIVE int* indices(int c, int m)
{
	std::vector<int>& i = meshes[size_t(c)].part[m].idx;
	for (size_t k = 0; k + 2 < i.size(); k += 3) std::swap(i[k + 1], i[k + 2]);
	return i.data();
}
EMSCRIPTEN_KEEPALIVE void tick(double dt, double steer, double throttle, double brake, double handbrake, int nitro)
{
	DriverInput in; in.steer = steer; in.throttle = throttle; in.brake = brake; in.handbrake = handbrake; in.nitro = nitro;
	CarSlot& p = g.cars[0];
	// Brake doubles as reverse once stopped.
	if (p.v.gear == -1) { in.throttle = brake; in.brake = throttle; if (throttle > 0 && p.v.speed < 1) p.v.shiftUp(); }
	else if (brake > 0 && throttle < .05 && p.v.speed < 1 && g.state == Session::State::Running && p.v.gear > -1) p.v.shiftDown();
	else if (p.v.gear == 0 && !p.v.shifting()) p.v.shiftUp();
	spare = std::min(spare + dt, 0.1);
	while (spare >= fps) { g.think(in, fps); g.moveAndCollide(fps); spare -= fps; }
}
EMSCRIPTEN_KEEPALIVE void shift(int d) { d > 0 ? g.cars[0].v.shiftUp() : g.cars[0].v.shiftDown(); }
EMSCRIPTEN_KEEPALIVE void recover() { g.recoverPlayer(); }
EMSCRIPTEN_KEEPALIVE int carCount() { return int(g.cars.size()); }
/** Per car: active, police, pos xyz, quat xyzw, steer, 4 spins, 4 hub drops, brake, nitro, slipSpeed (22 floats). */
EMSCRIPTEN_KEEPALIVE float* transforms()
{
	xf.clear();
	for (const CarSlot& c : g.cars)
	{
		const RigidState& b = c.v.body;
		for (double f : {double(c.active), double(c.police), b.pos.x, b.pos.z, b.pos.y, -b.rot.x, -b.rot.z, -b.rot.y, b.rot.w, c.v.wheel[0].steer}) xf.push_back(float(f));
		for (const WheelState& w : c.v.wheel) xf.push_back(float(w.spin));
		for (const WheelState& w : c.v.wheel) xf.push_back(float(w.hubDrop));
		double slip = 0; for (const WheelState& w : c.v.wheel) if (w.contact && w.tire.saturation > 1.2) slip = std::max(slip, w.tire.slipSpeed);
		xf.push_back(float(c.v.input.brake)); xf.push_back(c.v.nitroActive); xf.push_back(float(slip)); xf.push_back(float(c.impact));
	}
	return xf.data();
}
EMSCRIPTEN_KEEPALIVE float* readHud()
{
	const CarSlot& p = g.cars[0]; const Vehicle& v = p.v;
	int racers = 0; for (const CarSlot& c : g.cars) racers += !c.police;
	hud.clear();
	for (double f : {v.speedKmh(), v.rpm(), double(v.gear), v.nitro, double(int(g.state)), g.clock, double(g.position), double(racers), double(p.entry.lap), p.entry.lapTime,
		p.entry.lastLap, p.entry.bestLap, g.style.total, g.style.chain, g.style.multiplier, g.pursuit.heat, g.pursuit.bust, g.pursuit.evade, double(int(g.pursuit.state)), double(g.reward),
		v.damage, double(p.here.index), v.slipstream, g.nearestCop, double(p.entry.lapValid), v.accelLat / kGravity, p.entry.progress, v.driftAngle, double(g.unitsLeft()), carModel(p.look[CarLook::Model]).redline / v.p.limiterRpm}) hud.push_back(float(f));
	return hud.data();
}
EMSCRIPTEN_KEEPALIVE int nodeCount() { return g.track.count(); }
EMSCRIPTEN_KEEPALIVE float* nodeLine() { buf.clear(); for (const TrackNode& n : g.track.nodes) { buf.push_back(float(n.pos.x)); buf.push_back(float(n.pos.y)); } return buf.data(); }
EMSCRIPTEN_KEEPALIVE float* lamps(int) { buf.clear(); buf.push_back(0); for (const Vec3& l : TrackMesh(g.track).lampPositions()) { buf.push_back(float(l.x)); buf.push_back(float(l.z)); buf.push_back(float(l.y)); } buf[0] = float((buf.size() - 1) / 3); return buf.data(); }
EMSCRIPTEN_KEEPALIVE float* sound(int frames, double rate)
{
	static double last = 0; if (rate != last) { synth.setRate(rate); last = rate; }
	const Vehicle& v = g.cars[0].v; double sl = 0, ru = 0;
	for (const WheelState& w : v.wheel) if (w.contact) { sl = std::max(sl, saturate((w.tire.saturation - 1.0) / 1.5) * saturate(w.tire.slipSpeed / 6)); if (w.surface == Surface::Kerb && g.track.info.theme != Theme::NeonCoast) ru = 1; }
	double si = 0; for (const CarSlot& c : g.cars) if (c.police && c.active) si = std::max(si, saturate(1 - (c.v.body.pos - v.body.pos).len() / 160) * .8);
	tone.siren = float(si); const CarModel& k = carModel(g.cars[0].look[CarLook::Model]); tone.engine = k.engine; tone.rpm = float(v.rpm() * k.redline / v.p.limiterRpm); tone.load = float(v.appliedThrottle); tone.squeal = float(sl); tone.speed = float(v.speed); tone.rumble = float(ru);
	audio.resize(size_t(frames)); synth.render(audio.data(), frames, 1, tone); return audio.data();
}
}
