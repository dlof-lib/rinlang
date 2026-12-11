// (yaw/pitch تُكتب فقط إن رُبطت بخلية warp: yaw={ang} — مثل frame في To2bPlayer)
// يتحقق أن <View3D>/<Player3D> يتوسّعان ويستوردان 3d تلقائياً:
//   g++ -std=c++17 -I app/src/main/cpp/indsin tests/3d/indsin_view3d_test.cpp -o /tmp/v3 && /tmp/v3
#include "rin_indsin_tags.h"
#include <iostream>
int main() {
    int fails = 0;
    auto has = [&](const std::string& out, const std::string& needle, const char* what) {
        if (out.find(needle) == std::string::npos) { ++fails; std::cerr << "FAIL " << what << "\n"; }
    };
    std::string src = "@view Main\n<Column>\n<View3D name=\"Main\" yaw={a} width=300 />\n<Player3D name=\"Main\" yaw={ang} pitch={tilt} />\n</Column>\n";
    std::string out = indsin::tags::desugar(src);
    has(out, "@import \"3d\";", "auto-import");
    has(out, "d3_indsinUri", "View3D expands to the SVG image");
    has(out, "d3_indsinInfo", "info line");
    has(out, "ang = ang + 15", "Player3D writes the yaw cell");
    has(out, "tilt = tilt + 15", "Player3D writes the pitch cell");
    std::string plain = indsin::tags::desugar("@view Main\n<Column><Text>hi</Text></Column>\n");
    if (plain.find("@import \"3d\"") != std::string::npos) { ++fails; std::cerr << "FAIL no import without View3D\n"; }
    std::cout << (fails ? "FAILED\n" : "6/6 passed\n");
    return fails;
}
