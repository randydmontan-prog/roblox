// The hub: wardrobe rules, poses, the walk about the quay and both mini-games.
static double lowest(const Mesh& m) { double z = 1e9; for (const MeshPart& p : m.part) for (const Vec3& v : p.v) z = std::min(z, v.z); return z; }

static void hubTests()
{
	puts("\n-- Hub");
	{
		Wardrobe w; int cash = 1000;
		within("starting outfit is free", w.owns(Outfit::Top, w.worn[Outfit::Top]) && w.owns(Outfit::Shoes, w.worn[Outfit::Shoes]) && w.owns(Outfit::Hat, 0), 1, 1);
		within("unpaid hat stays off", w.wear(Outfit::Hat, Outfit::Cap), 0, 0);
		within("race helmet is too dear", w.buy(Outfit::Hat, Outfit::Helmet, cash), 0, 0);
		within("cap bought", w.buy(Outfit::Hat, Outfit::Cap, cash), 1, 1); within("cash after the cap", cash, 880, 880); within("cap worn", w.worn[Outfit::Hat], Outfit::Cap, Outfit::Cap);
		within("not charged twice", w.buy(Outfit::Hat, Outfit::Cap, cash), 0, 0); within("colours are free", w.wear(Outfit::HatColour, 5), 1, 1);
		within("nonsense refused", w.buy(-1, 0, cash) || w.buy(Outfit::Top, 99, cash) || w.wear(99, 0) || w.wear(Outfit::Top, -1), 0, 0); within("cash untouched", cash, 880, 880);
		int shoes = 0, hats = 0, clothes = 0; for (int c = 0; c < Outfit::choices(Outfit::Shoes); ++c) shoes += Wardrobe::price(Outfit::Shoes, c) > 0; for (int c = 0; c < Outfit::choices(Outfit::Hat); ++c) hats += Wardrobe::price(Outfit::Hat, c) > 0;
		for (int o : {int(Outfit::Top), int(Outfit::Bottoms)}) for (int c = 0; c < Outfit::choices(o); ++c) clothes += Wardrobe::price(o, c) > 0;
		within("clothes for sale", clothes, 10, 40); within("shoes for sale", shoes, 5, 20); within("hats for sale", hats, 5, 20);
		within("drink bought", Hub::order(0, w, cash), 1, 1); within("a weaker drink is refused", Hub::order(0, w, cash), 0, 0); within("boosted payout", w.payout(1000), 1100, 1100); within("bonus used up", w.payout(1000), 1000, 1000);
	}
	{
		int bad = 0, faces = 0; double worst = 0, tris = 0; std::set<std::string> kinds;
		auto look = [&](const Mesh& m) { for (const MeshPart& p : m.part) { if (p.n.size() != p.v.size() || p.uv.size() != 2 * p.v.size()) ++bad; for (const Vec3& v : p.v) bad += !std::isfinite(v.x + v.y + v.z); for (const Vec3& n : p.n) bad += std::fabs(n.len() - 1) > 1e-3; for (int i : p.idx) bad += i < 0 || size_t(i) >= p.v.size(); } };
		// Every garment and every hair style, on every build.
		for (int o : {int(Outfit::Top), int(Outfit::Bottoms), int(Outfit::Shoes), int(Outfit::Hat), int(Outfit::Hair), int(Outfit::Beard), int(Outfit::Glasses)}) for (int c = 0; c < Outfit::choices(o); ++c)
		{
			Outfit f; f.set(o, c); f.set(Outfit::Build, c); std::string sum; size_t n = 0;
			for (int p = 0; p < Avatar::kParts; ++p) { const Mesh m = Avatar::part(f, p); look(m); n += m.triangles(); double a = 0; for (const MeshPart& q : m.part) for (const Vec3& v : q.v) a += v.x * 3 + std::fabs(v.y) * 5 + v.z * 7; sum += std::to_string(a) + ","; }
			kinds.insert(std::to_string(o) + sum); tris = std::max(tris, double(n)); ++faces;
		}
		within("outfit pieces: bad vertices, normals, indices", bad, 0, 0); within("garments and styles that look different", double(kinds.size()) - faces, 0, 0); within("heaviest figure (triangles)", tris, 20000, 130000);
		for (int act = 0; act < Motion::ActCount; ++act) for (double speed : {0.0, 1.5, 4.4}) for (int k = 0; k < 8; ++k)
		{
			if (speed > 0 && act) continue;
			Motion g; g.act = act; g.speed = speed; g.phase = k * .8; g.t = k * .7; g.power = k / 7.0; Outfit f; f.pick[Outfit::Build] = k % 5;
			double foot = 1e9; for (int p : {int(Avatar::FootL), int(Avatar::FootR)}) { Mesh m; Avatar::append(m, Avatar::part(f, p), Avatar::pose(f, g)[size_t(p)]); foot = std::min(foot, lowest(m)); }
			worst = std::max(worst, foot < 0 ? -foot : std::max(0.0, foot - (speed > 2 || act == Motion::Cheer ? .06 : .0)));
		}
		within("feet off the ground, or through it (m)", worst, 0, .025);
		// Grounded foot stays put while walking: its speed against the ground, averaged.
		Outfit f; const double dt = .005; auto sole = [](const Joint& j, double x) { return j.at + j.turn.rotate({x, 0, -.085}); };
		for (double v : {1.65, 4.4})
		{
			// Whatever part of a sole touches the ground must stand still on it.
			double slide = 0; int n = 0; Motion g; g.speed = v; Avatar::Pose was{}; for (int i = 0; i < 1200; ++i) { g.phase += v * dt * Avatar::stepRate(v); const Avatar::Pose p = Avatar::pose(f, g); for (int k = 0; k < 2; ++k) for (double x : {-.07, .185}) { const Vec3 a = sole(p[size_t(Avatar::FootL + k)], x), o = sole(was[size_t(Avatar::FootL + k)], x); if (i && a.z < .012 && o.z < .012) { slide += std::fabs((a.x - o.x) / dt + v); ++n; } } was = p; }
			within(v < 2 ? "foot slide at a walk (m/s)" : "foot slide at a run (m/s)", n ? slide / n : 9, 0, .12 * v); within("sole on the ground (samples)", n, 200, 4800);
		}
	}
	{
		int inside = 0; for (int s = 0; s < Hub::SpotCount; ++s) { const Hub::Place& p = Hub::place(s); inside += Hub::blocked(p.sx, p.sy, .26); }
		within("places to stand that are inside something", inside, 0, 0);
		// Every shop can be walked to from the start: flood fill on a 0.2 m grid.
		const int W = 250, H = 130; std::vector<char> seen(size_t(W * H), 0); std::vector<int> q; Hub h; auto cell = [&](double x, double y) { return int((y + 9) / .2) * W + int((x + 25) / .2); }; q.push_back(cell(h.x, h.y)); seen[size_t(q[0])] = 1;
		for (size_t i = 0; i < q.size(); ++i) for (int d : {1, -1, W, -W}) { const int c = q[i] + d; if (c < 0 || c >= W * H || seen[size_t(c)] || Hub::blocked((c % W) * .2 - 24.9, (c / W) * .2 - 8.9, .27)) continue; seen[size_t(c)] = 1; q.push_back(c); }
		int cut = 0; for (int s = 0; s < Hub::SpotCount; ++s) { const Hub::Place& p = Hub::place(s); bool ok = false; for (int c : q) ok |= std::hypot((c % W) * .2 - 24.9 - p.x, (c / W) * .2 - 8.9 - p.y) < p.reach * .9; cut += !ok; }
		within("spots that cannot be reached", cut, 0, 0); within("open floor (m2)", double(q.size()) * .04, 400, 900);
		// A player mashing the stick never ends up in a wall or the sea, and the camera never leaves the street.
		Rng g(9); int cash = 0, stuck = 0, lens = 0; double a = 0, b = 0; for (int i = 0; i < 60 * 240; ++i) { if (i % 70 == 0) { a = g.range(-1, 1); b = g.range(-1, 1); h.look(g.range(-1, 1), g.range(-.3, .3)); } h.update(1 / 60.0, a, b, i % 500 > 200, cash); stuck += Hub::blocked(h.x, h.y, .20) || std::fabs(h.x) > Hub::kX || h.y > Hub::kSea || h.y < Hub::kDeep; const Hub::View v = h.view(1 / 60.0); lens += v.at.z < .1 || !std::isfinite(v.at.x) || v.at.x < -Hub::kX || v.at.x > Hub::kX || v.at.y < Hub::kDeep; }
		within("frames inside a wall", stuck, 0, 0); within("camera frames out of bounds", lens, 0, 0);
		int hit = 0; for (int i = 0; i < 6000; ++i) { h.update(1 / 60.0, 0, 0, false, cash); for (int k = 0; k < Hub::kWalkers; ++k) { const Vec3 w = h.walkerAt(k); hit += Hub::blocked(w.x, w.y, .2); } } within("strollers walking through things", hit, 0, 0);
	}
	{
		int cash = 100; ReactionGame r; within("arcade takes the fee", r.start(cash, .5) && cash == 75, 1, 1); r.press(cash); within("jumping the light wins nothing", r.foul && cash == 75, 1, 1);
		r.start(cash, .5); while (r.state == ReactionGame::Staging) r.update(.001); for (int i = 0; i < 180; ++i) r.update(.001); r.press(cash); within("a 0.18 s reaction pays", cash, 300, 300);
		cash = 10; within("no credit at the arcade", r.start(cash, .5), 0, 0);
		cash = 25; HoopGame g; g.start(cash); while (g.state != HoopGame::Done) { if (g.state == HoopGame::Aim && std::fabs(g.needle() - HoopGame::kIdeal) < .02) g.release(); g.update(.004, cash); } within("five clean throws", g.made, 5, 5); within("hoop prize", cash, 200, 200);
		cash = 25; g.start(cash); while (g.state != HoopGame::Done) { if (g.state == HoopGame::Aim && g.needle() < .3) g.release(); g.update(.004, cash); } within("five bad throws", g.made, 0, 0); within("nothing for missing", cash, 0, 0);
		Hub h; cash = 25; h.use(Hub::Court); h.hoop.start(cash); while (std::fabs(h.hoop.needle() - HoopGame::kIdeal) > .02) h.update(.004, 0, 0, false, cash); h.hoop.release(); double near = 9; for (int i = 0; i < 400; ++i) { h.update(.004, 0, 0, false, cash); near = std::min(near, (h.ball() - Hub::ring()).len()); } within("a good throw passes through the ring (m)", near, 0, .07);
	}
	const Mesh m = Hub::place(); audit("hub", m, 100000, 700000);
}
