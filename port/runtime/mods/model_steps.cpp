// A character's steps on a KH2 map: the map's PAX plays its ground's effect where a foot comes down (KH2's
// YS::OBJ::footprint, docs/KH2_MAPS.md, "Steps"), when a KH2 motion's trigger 0x13 passes or a line of the model's
// <model>.steps.txt does (docs/KH2_MODELS.md, "Steps"). Only the player and the party (the game's seats).

#include "model_parts.h"

#include "../rooms/kh2_map.h"

namespace khdays::model_parts {

namespace {

namespace kh2 = khdays::assets::kh2;

// The words for an action pair (its left foot's number; the lower foot's is played), named after the motions of
// Sora's P_EX100.mset whose trigger 0x13s use them: A001 walk 0/1, A002 run 2/3, A003 jump 4/5, A005 land 6/7, A000
// idle 8/9 (YS::ACTION_IDLE::control 0x4cfa60's own 8/9), most battle motions 12/13
constexpr std::pair<const char *, int> kActionWords[] = {{"walk", 0}, {"run", 2},  {"jump", 4},
                                                         {"land", 6}, {"idle", 8}, {"battle", 12}};

// KH2's trigger window (models.cpp play_face's): `f` passed going from `before` to `now` (before < 0: entering)
bool passed(float f, float before, float now)
{
    return before < 0.0F ? f <= now : now >= before ? f > before && f <= now : f > before || f <= now;
}

// the game animation each seat's body played last and its frame, by its render object
struct DaysClock {
    std::string name;
    float frame = 0.0F;
    unsigned seen = 0;
};
std::unordered_map<const void *, DaysClock> days_clocks;

// what each seat's body played at its last draw (for its stops and starts): the game animations, the heaviest first
struct GroundState {
    std::vector<std::string> names;
    unsigned seen = 0;
};
std::unordered_map<const void *, GroundState> ground_states;

bool listed(const std::vector<std::string> &names, const std::string &name)
{
    return std::find(names.begin(), names.end(), name) != names.end();
}

// Whether `object` is the render object of a seat's actor (the player's or the party's): the actor's scene node
// (+0x20) has its render object 0x24 after it (khdays_models_actor_state)
bool of_seat(const void *object)
{
    const KhdaysRef ref = KHDAYS_REF(object);
    for (int seat = 0; seat < 4; ++seat) { // (the game's four: data_020429c8)
        const KhdaysRef a = khdays_link_seat_actor(seat);
        if (a == 0 || !khdays_game_ram(a + 0x20) || !khdays_game_ram(a + 0x23))
            continue;
        KhdaysRef node = 0;
        std::memcpy(&node, KHDAYS_W(a + 0x20), 4);
        if (node != 0 && node + 0x24U == ref)
            return true;
    }
    return false;
}

} // namespace

void load_steps(Model &model, const std::string &path, const std::vector<std::uint8_t> *mdlx)
{
    const auto file = u8(path);
    const auto list = file.parent_path() / (file.stem().u8string() + u8".steps.txt");
    // its feet and toes: the model's part table (the mdlx's), its bones' joints (the importer names them kh2_<bone>)
    std::shared_ptr<const kh2::MotionSkeleton> skeleton = model.kh2_own_skeleton;
    if (!skeleton && mdlx != nullptr && !mdlx->empty()) {
        try {
            skeleton = std::make_shared<kh2::MotionSkeleton>(kh2::read_motion_skeleton(mdlx->data(), mdlx->size()));
        } catch (const std::exception &) {
            skeleton = nullptr; // (no KH2 model: its steps where it stands)
        }
    }
    if (skeleton) {
        const int parts[4] = {kh2::kPartLeftFoot, kh2::kPartRightFoot, kh2::kPartLeftToes, kh2::kPartRightToes};
        for (std::size_t k = 0; k < 4; ++k) {
            const int bone = skeleton->parts[static_cast<std::size_t>(parts[k])];
            for (std::size_t j = 0; j < model.joints.size() && bone >= 0; ++j)
                if (model.joints[j].name == "kh2_" + std::to_string(bone))
                    model.steps.joints[k] = static_cast<int>(j);
        }
    }
    std::ifstream in(list);
    if (!in)
        return;
    const auto say = [&](const std::string &what) {
        std::fprintf(stderr, "models: %s.steps.txt: %s\n", path.c_str(), what.c_str());
        khdays_log("models: %s.steps.txt: %s", path.c_str(), what.c_str());
    };
    std::string line;
    int number = 0;
    while (std::getline(in, line)) {
        ++number;
        if (const auto hash = line.find('#'); hash != std::string::npos)
            line.erase(hash);
        std::istringstream words(line);
        std::string name;
        if (!(words >> name))
            continue;
        if (name == "stand" || name == "move") {
            std::vector<std::string> &names = name == "stand" ? model.steps.stand : model.steps.move;
            for (std::string animation; words >> animation;)
                names.push_back(animation);
            continue;
        }
        std::vector<StepLine> steps;
        std::string frame, action;
        bool ok = true, none = false;
        while (ok && words >> frame) {
            if (frame == "none" && steps.empty()) {
                none = true;
                continue;
            }
            StepLine s;
            char *end = nullptr;
            s.frame = std::strtof(frame.c_str(), &end);
            ok = end != frame.c_str() && *end == '\0' && s.frame >= 0.0F && !none && static_cast<bool>(words >> action);
            if (!ok)
                break;
            const auto word = std::find_if(std::begin(kActionWords), std::end(kActionWords),
                                           [&](const auto &w) { return action == w.first; });
            if (word != std::end(kActionWords)) {
                s.action = word->second;
                s.lower = true;
            } else {
                const long n = std::strtol(action.c_str(), &end, 10);
                ok = end != action.c_str() && *end == '\0' && n >= -32 && n <= 31;
                s.action = static_cast<int>(n);
            }
            steps.push_back(s);
        }
        if (!ok || (steps.empty() && !none)) {
            say("line " + std::to_string(number) +
                ": write `<slot or animation> <frame> <action> ...` (an action a number of KH2's, -32 to 31, or walk, "
                "run, jump, land, idle, battle), `<slot> none`, or `stand`/`move <animations>`; the line is ignored");
            continue;
        }
        char *end = nullptr;
        const unsigned long slot = std::strtoul(name.c_str(), &end, 10);
        if (end != name.c_str() && *end == '\0')
            model.steps.slots[static_cast<std::size_t>(slot)] = std::move(steps);
        else
            model.steps.animations[name] = std::move(steps);
    }
}

void play_steps(const Model &m, const std::vector<Mat> &posed, const Mat &to_world, const Mat &root)
{
    if (drawn_object == nullptr || !of_seat(drawn_object))
        return;
    const unsigned now = khdays_link_frame();
    // the steps passed since its last draw: the KH2 motion's (the steps file's for its slot, else its trigger
    // 0x13s, an action each: YS::ANMATR::ExecTriggerCallback 0x4d7ec8), or the game animation's lines
    std::vector<StepLine> fired;
    // stopping and starting (YS::ACTION_IDLE::control 0x4cfa60, each frame of the ground move: standing still in walk
    // or run, motion 1 or 2, prints 8 and 9; moving in idle, motion 0, 10 and 11): the game asking for a standing
    // animation where the heaviest was a moving one, or the other way, each foot its own
    if (!m.steps.stand.empty() && !m.steps.move.empty()) {
        std::vector<const Playing *> order;
        for (const Playing &p : playing)
            if (!p.name.empty())
                order.push_back(&p);
        std::stable_sort(order.begin(), order.end(), [](const Playing *a, const Playing *b) { return a->ratio > b->ratio; });
        GroundState &was = ground_states[drawn_object];
        if (now - was.seen <= 2U && !was.names.empty())
            for (const Playing *p : order) {
                if (listed(was.names, p->name))
                    continue; // (asked for before)
                if (listed(m.steps.stand, p->name) && listed(m.steps.move, was.names.front())) {
                    fired.push_back({0.0F, 8, false});
                    fired.push_back({0.0F, 9, false});
                } else if (listed(m.steps.move, p->name) && listed(m.steps.stand, was.names.front())) {
                    fired.push_back({0.0F, 10, false});
                    fired.push_back({0.0F, 11, false});
                }
            }
        was.names.clear();
        for (const Playing *p : order)
            was.names.push_back(p->name);
        was.seen = now;
        if (ground_states.size() > 64)
            std::erase_if(ground_states, [&](const auto &e) { return now - e.second.seen > 600U; });
    }
    if (face_motion.attributes != nullptr) {
        const auto own = m.steps.slots.find(static_cast<std::size_t>(std::max(0, face_motion.slot)));
        if (face_motion.slot >= 0 && own != m.steps.slots.end()) {
            for (const StepLine &s : own->second)
                if (passed(s.frame, face_motion.before, face_motion.ticks))
                    fired.push_back(s);
        } else {
            for (const auto &t : face_motion.attributes->triggers)
                if (t.id == 0x13 && !t.params.empty() &&
                    passed(static_cast<float>(t.frame), face_motion.before, face_motion.ticks))
                    fired.push_back({static_cast<float>(t.frame), static_cast<std::int16_t>(t.params[0]), false});
        }
        days_clocks.erase(drawn_object);
    } else {
        const Playing *most = nullptr;
        for (const Playing &p : playing)
            if (!p.name.empty() && (most == nullptr || p.ratio > most->ratio))
                most = &p;
        if (most == nullptr) {
            days_clocks.erase(drawn_object);
        } else {
            DaysClock &clock = days_clocks[drawn_object];
            // entered: only as it begins (its first frame), not where a fall takes up a jump or a KH2 motion hands
            // back
            const bool kept = clock.name == most->name && now - clock.seen <= 2U;
            const float before = kept ? clock.frame : most->frame <= 1.0F ? -1.0F : most->frame;
            if (const auto own = m.steps.animations.find(most->name); own != m.steps.animations.end())
                for (const StepLine &s : own->second)
                    if (passed(s.frame, before, most->frame))
                        fired.push_back(s);
            clock = {most->name, most->frame, now};
            if (days_clocks.size() > 64)
                std::erase_if(days_clocks, [&](const auto &e) { return now - e.second.seen > 600U; });
        }
    }
    const auto world_of = [&](int joint) {
        const auto j = static_cast<std::size_t>(joint);
        const Mat w = mul(to_world, mul(posed[j], inverse(m.joints[j].inverse_bind)));
        return std::array<float, 3>{w[12], w[13], w[14]};
    };
    const auto &js = m.steps.joints;
    const bool feet = std::all_of(js.begin(), js.end(), [&](int j) { return j >= 0 && std::size_t(j) < posed.size(); });
    std::array<std::array<float, 3>, 4> at{};
    if (feet)
        for (std::size_t k = 0; k < 4; ++k)
            at[k] = world_of(js[k]);
    // where it stands and the way it faces: its root's place and its z axis (a Days model faces +z: assumed)
    const Mat body = mul(to_world, root);
    const std::array<float, 3> stands{body[12], body[13], body[14]}, faces{body[8], body[9], body[10]};
    // a KH1 room's water: on the ground while the heaviest animation is a standing or moving one of its lists
    const Playing *heaviest = nullptr;
    for (const Playing &p : playing)
        if (!p.name.empty() && (heaviest == nullptr || p.ratio > heaviest->ratio))
            heaviest = &p;
    const bool still = heaviest != nullptr && listed(m.steps.stand, heaviest->name);
    const bool moving = heaviest != nullptr && listed(m.steps.move, heaviest->name);
    const std::array<std::array<float, 3>, 2> both{at[0], at[1]};
    khdays::kh2_map::wade(drawn_object, stands, feet ? &both : nullptr, faces, still || moving, still);
    for (const StepLine &s : fired) {
        int action = s.action;
        if (s.lower && feet && at[1][1] < at[0][1])
            ++action;
        const bool foot = feet && action >= 0 && action <= 19;
        const std::size_t side = static_cast<std::size_t>(action & 1);
        khdays::kh2_map::step(action, stands, foot ? &at[side] : nullptr, foot ? &at[2 + side] : nullptr, faces);
    }
}

} // namespace khdays::model_parts
