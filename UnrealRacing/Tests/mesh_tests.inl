// Included by core_tests.cpp. Validates generated geometry and, with an argument-free
// run, writes scene.bin for the optional preview renderer.
static double signedVolume(const Mesh& m, Mat only)
{
	double v = 0; const MeshPart& p = m.part[int(only)];
	for (size_t i = 0; i < p.idx.size(); i += 3) v += p.v[size_t(p.idx[i])].dot(p.v[size_t(p.idx[i + 1])].cross(p.v[size_t(p.idx[i + 2])])) / 6;
	return v;
}
static void audit(const char* name, const Mesh& m, double loT, double hiT)
{
	size_t bad = 0;
	for (const MeshPart& p : m.part)
	{
		for (int i : p.idx) if (i < 0 || size_t(i) >= p.v.size()) ++bad;
		for (const Vec3& v : p.v) if (!std::isfinite(v.x + v.y + v.z)) ++bad;
		for (const Vec3& n : p.n) if (std::fabs(n.len() - 1) > 1e-3) ++bad;
		if (p.n.size() != p.v.size() || p.uv.size() != 2 * p.v.size()) ++bad;
	}
	char b[96]; snprintf(b, sizeof b, "%s: triangles", name); within(b, double(m.triangles()), loT, hiT);
	snprintf(b, sizeof b, "%s: bad indices/verts/normals", name); within(b, double(bad), 0, 0);
}
static void dump(std::ofstream& o, uint32_t group, const Mesh& m)
{
	for (int k = 0; k < kMatCount; ++k)
	{
		const MeshPart& p = m.part[k];
		if (p.idx.empty()) continue;
		const uint32_t h[4] = {group, uint32_t(k), uint32_t(p.v.size()), uint32_t(p.idx.size())};
		o.write(reinterpret_cast<const char*>(h), 16);
		for (size_t i = 0; i < p.v.size(); ++i) { const float f[6] = {float(p.v[i].x), float(p.v[i].y), float(p.v[i].z), float(p.n[i].x), float(p.n[i].y), float(p.n[i].z)}; o.write(reinterpret_cast<const char*>(f), 24); }
		o.write(reinterpret_cast<const char*>(p.idx.data()), std::streamsize(p.idx.size() * 4));
	}
}
static void carMeshTests()
{
	puts("\n-- car geometry");
	VehicleParams vp;
	std::ofstream o("car.bin", std::ios::binary);
	const Mesh body = CarMesh::body(vp), wr = CarMesh::wheel(vp, false), wl = CarMesh::wheel(vp, true);
	audit("car body", body, 20000, 260000); audit("wheel", wr, 2000, 12000);
	within("tyre faces outward (volume > 0)", signedVolume(wr, Mat::Rubber), 0.01, 0.2);
	within("mirrored tyre faces outward", signedVolume(wl, Mat::Rubber), 0.01, 0.2);
	{
		Mesh in; CarMesh::cockpit(in, 0); double out = -1;
		for (const MeshPart& p : in.part) for (const Vec3& v : p.v) out = std::max(out, v.z - CarMesh::shellTop(v.x, v.y));
		within("cabin parts through the roof (m)", out, -1, -0.004);
	}
	dump(o, 0, body); dump(o, 1, wr); dump(o, 2, wl);
}

static void circuitMeshTests(const Track& t, int id)
{
	printf("\n-- circuit geometry: %s\n", t.info.name);
	VehicleParams vp;
	char file[32]; snprintf(file, sizeof file, "map%d.bin", id);
	std::ofstream o(file, std::ios::binary);
	const TrackMesh tm(t);
	{
		const std::vector<TrackMesh::Placement> spots = tm.grassSpots(3);
		double bad = 0; for (const auto& q : spots) { const TrackPoint w = t.sample(q.pos.x, q.pos.y); if (std::fabs(w.lateral) < t.halfWidth + .3 || std::fabs(w.height - q.pos.z) > .08) ++bad; }
		within("grass tufts", double(spots.size()), t.info.theme == Theme::NeonCoast ? 0 : 200, 60000);
		within("grass on the road or floating", bad, 0, 0);
	}
	double up = 1e9; size_t total = 0;
	for (int i = 0; i < t.count(); i += 60)
	{
		const int to = std::min(i + 60, t.count());
		const Mesh r = tm.roadChunk(i, to), d = tm.detailChunk(i, to);
		for (Mat k : {Mat::Asphalt, Mat::Grass, Mat::Gravel, Mat::Sand, Mat::Sidewalk, Mat::KerbRed}) for (const Vec3& n : r.part[int(k)].n) up = std::min(up, n.z);
		total += r.triangles() + d.triangles();
		if (i == 0) { audit("road chunk", r, 500, 20000); audit("detail chunk", d, 500, 120000); }
		dump(o, 3, r); dump(o, 3, d);
	}
	within("road surfaces never face down: min normal z", up, 0.0, 1.0);
	const Mesh lm = tm.landmarks(), tr = tm.scenery(7);
	if (t.info.theme != Theme::NeonCoast)
	{
		double high = -1e9; // hillside must not pour into the garages
		for (double s = -28; s <= 120; s += 4) for (double d = 1.5; d <= 22; d += 1.5)
		{
			const Vec3 g = t.pointAt(std::fmod(s + t.length, t.length), t.barrier() + d);
			const double z0 = t.pointAt(t.length - 30, t.barrier() + 9).z, z1 = t.pointAt(122, t.barrier() + 9).z;
			high = std::max(high, tm.terrainHeight(g.x, g.y) - lerpd(z0, z1, (s + 30) / 152));
		}
		Mesh pit; tm.pitBuilding(pit); // solid boxes enclose positive volume only when they face outwards
		within("pit concrete faces outward (m3)", signedVolume(pit, Mat::Concrete), 1000, 6000);
		within("ground above the pit floor (m)", high, -.5, .03);
	}
	audit("landmarks", lm, 1000, 60000); audit("scenery", tr, 5000, 700000);
	{
		double clash = 0; const std::vector<TrackMesh::Plant> ps = tm.plants(7);
		for (const auto& q : ps) { const TrackPoint w = t.sample(q.at.pos.x, q.at.pos.y); if (std::fabs(w.lateral) < t.barrier() + 3 || std::fabs(w.height - q.at.pos.z) > .2) ++clash; }
		for (int k = 0; k < TrackMesh::kPlantKinds; ++k) { audit("plant", TrackMesh::plant(k), 100, 1500); audit("far plant", TrackMesh::plant(k, true), 50, 400); }
		within("plants", double(ps.size()), t.info.theme == Theme::NeonCoast ? 0 : 500, 3200); within("plants on the road or floating", clash, 0, 0); 
		// Props may line the road but never stand on it.
		double low = 1e9; for (int k : {int(Mat::Wood), int(Mat::Rock)}) for (const Vec3& v : tr.part[k].v) { const TrackPoint w = t.sample(v.x, v.y); if (v.z < w.height + 4.5) low = std::min(low, std::fabs(w.lateral) - t.barrier()); }
		if (low < 1e8) within("nearest prop to the barrier (m)", low, 0.2, 100);
		int gaps = 0; for (int i = 0; i < t.count(); ++i) for (int s = -1; s <= 1; s += 2) if (tm.guardrail(i, s) && tm.wallChunk(i, i + 1).triangles() == 0) ++gaps;
		within("guardrail without a solid wall", gaps, 0, 0);
	}
	double x0, y0, x1, y1; tm.bounds(420, x0, y0, x1, y1);
	const double cell = 8; const Mesh te = tm.terrain(x0, y0, int((x1 - x0) / cell), int((y1 - y0) / cell), cell);
	audit("terrain", te, 50000, 200000);
	dump(o, 3, lm); dump(o, 3, tr); dump(o, 3, te);
	// The terrain grid must never poke through the road.
	double poke = -1e9;
	for (Mat gm : {Mat::Grass, Mat::Sand, Mat::Sidewalk, Mat::Rock}) { const MeshPart& g = te.part[int(gm)];
	for (size_t i = 0; i < g.idx.size(); i += 3)
	{
		const Vec3 c = (g.v[size_t(g.idx[i])] + g.v[size_t(g.idx[i + 1])] + g.v[size_t(g.idx[i + 2])]) * (1 / 3.0);
		const TrackPoint q = t.sample(c.x, c.y);
		if (std::fabs(q.lateral) < t.halfWidth + 1.5) poke = std::max(poke, c.z - q.height);
	} }
	within("terrain stays below the road by (m)", -poke, 0.1, 3);
	within("whole circuit triangles", double(total + lm.triangles() + tr.triangles() + te.triangles()), 1e5, 2e6);
	std::ofstream j(std::string("cars") + char('0' + id) + ".json"); // grid layout for the preview
	j << "[";
	for (int i = 0; i < 8; ++i) { Vec3 f, u; const Vec3 p = t.pointAt(t.length - 12 - 9.0 * i, i & 1 ? 2.8 : -2.8, &f, &u); const Quat q = Quat::fromFrame(f, u); const Vec3 c = p + u * vp.cgHeight; j << (i ? "," : "") << "[" << c.x << "," << c.y << "," << c.z << "," << q.x << "," << q.y << "," << q.z << "," << q.w << "]"; }
	j << "]";
}
