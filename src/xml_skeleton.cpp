// =====================================================================
// Leitor de TMX do Tiled (laboratorio).
//
// Este arquivo NAO faz parte do jogo e NAO esta no CMakeLists. E uma
// ferramenta para ver, no terminal, o que o motor vai precisar ler.
// Compile sozinho, da raiz do projeto:
//
//   $env:PATH = 'C:\msys64\mingw64\bin;' + $env:PATH
//   g++ -std=c++20 -Wall -Wextra -o xml_skeleton.exe src\xml_skeleton.cpp
//   .\xml_skeleton.exe assets\maps\map.tmx
//
// O que ele faz:
//   1. le o XML do mapa (tokenizer proprio, sem biblioteca);
//   2. le o <tileset> e o .tsx apontado por ele;
//   3. le o CSV de cada camada;
//   4. converte GID -> id local (gid - firstgid) e imprime a grade.
//
// As tres regras que importam (o resto e encanamento):
//   - GID 0            = celula vazia;
//   - id local         = gid - firstgid (firstgid nao e 1 por decreto);
//   - bits altos do GID= espelho/rotacao; mascare antes de procurar.
//
// Proximo passo (fora deste arquivo): desenhar essa grade no Tilemap.
// =====================================================================

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

// ---------------------------------------------------------------------
// Arvore de tags
// ---------------------------------------------------------------------

struct Node {
    std::string name;
    std::vector<std::pair<std::string, std::string>> attrs;
    std::vector<Node> children;
    std::string text;

    [[nodiscard]] const std::string* attr(std::string_view key) const {
        for (const auto& [k, v] : attrs) {
            if (k == key) {
                return &v;
            }
        }
        return nullptr;
    }

    [[nodiscard]] const Node* child(std::string_view wanted) const {
        for (const Node& c : children) {
            if (c.name == wanted) {
                return &c;
            }
        }
        return nullptr;
    }
};

// ---------------------------------------------------------------------
// Cursor: onde estamos no texto (indice) e em que linha (para erro)
// ---------------------------------------------------------------------

struct Cursor {
    const std::string& src;
    std::size_t i = 0;

    [[nodiscard]] bool eof() const { return i >= src.size(); }

    [[nodiscard]] char peek(std::size_t ahead = 0) const {
        return i + ahead < src.size() ? src[i + ahead] : '\0';
    }

    [[nodiscard]] bool startsWith(std::string_view s) const {
        return src.compare(i, s.size(), s) == 0;
    }

    void advance(std::size_t n = 1) { i += n; }

    [[nodiscard]] int line() const {
        int n = 1;
        const std::size_t end = i < src.size() ? i : src.size();
        for (std::size_t k = 0; k < end; ++k) {
            if (src[k] == '\n') {
                ++n;
            }
        }
        return n;
    }
};

[[noreturn]] void fail(const Cursor& c, const std::string& message) {
    throw std::runtime_error("linha " + std::to_string(c.line()) + ": " + message);
}

// ---------------------------------------------------------------------
// Entidades: &amp; &lt; &gt; &quot; &apos;
// ---------------------------------------------------------------------

std::string decodeEntities(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());

    for (std::size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] != '&') {
            out += raw[i];
            continue;
        }

        const std::size_t semi = raw.find(';', i + 1);
        if (semi == std::string::npos) {
            out += '&'; // '&' solto nao e entidade
            continue;
        }

        const std::string name = raw.substr(i + 1, semi - i - 1);
        if (name == "amp") {
            out += '&';
        } else if (name == "lt") {
            out += '<';
        } else if (name == "gt") {
            out += '>';
        } else if (name == "quot") {
            out += '"';
        } else if (name == "apos") {
            out += '\'';
        } else {
            out += raw.substr(i, semi - i + 1); // desconhecida: preserva
        }
        i = semi;
    }
    return out;
}

// ---------------------------------------------------------------------
// Tokenizer
// ---------------------------------------------------------------------

void skipWhitespace(Cursor& c) {
    while (!c.eof()) {
        const char ch = c.peek();
        if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') {
            return;
        }
        c.advance();
    }
}

// Pula <?xml ... ?> e <!-- ... -->.
void skipMisc(Cursor& c) {
    for (;;) {
        skipWhitespace(c);
        if (c.startsWith("<?")) {
            const std::size_t end = c.src.find("?>", c.i);
            if (end == std::string::npos) {
                fail(c, "prologo '<?' sem '?>'");
            }
            c.i = end + 2;
        } else if (c.startsWith("<!--")) {
            const std::size_t end = c.src.find("-->", c.i + 4);
            if (end == std::string::npos) {
                fail(c, "comentario sem '-->'");
            }
            c.i = end + 3;
        } else {
            return;
        }
    }
}

std::string readName(Cursor& c) {
    const std::size_t start = c.i;
    while (!c.eof()) {
        const char ch = c.peek();
        const bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                        (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' ||
                        ch == ':' || ch == '.';
        if (!ok) {
            break;
        }
        c.advance();
    }
    if (c.i == start) {
        fail(c, "esperava um nome de tag");
    }
    return c.src.substr(start, c.i - start);
}

std::string readAttributeValue(Cursor& c) {
    const char quote = c.peek();
    if (quote != '"' && quote != '\'') {
        fail(c, "esperava aspas no valor do atributo");
    }
    c.advance();
    const std::size_t start = c.i;
    while (!c.eof() && c.peek() != quote) {
        c.advance();
    }
    if (c.eof()) {
        fail(c, "valor de atributo sem aspas de fechamento");
    }
    const std::string raw = c.src.substr(start, c.i - start);
    c.advance();
    return decodeEntities(raw);
}

Node parseElement(Cursor& c);

Node parseElement(Cursor& c) {
    if (c.peek() != '<') {
        fail(c, "esperava '<'");
    }
    c.advance();

    Node node;
    node.name = readName(c);

    // Cabecalho: atributos ate '>' ou '/>'.
    for (;;) {
        skipWhitespace(c);
        if (c.startsWith("/>")) {
            c.advance(2);
            return node;
        }
        if (c.peek() == '>') {
            c.advance();
            break;
        }
        if (c.eof()) {
            fail(c, "tag <" + node.name + "> sem '>'");
        }

        const std::string key = readName(c);
        skipWhitespace(c);
        if (c.peek() != '=') {
            fail(c, "atributo '" + key + "' sem '='");
        }
        c.advance();
        skipWhitespace(c);
        node.attrs.emplace_back(key, readAttributeValue(c));
    }

    // Conteudo ate </nome>.
    std::string rawText;
    for (;;) {
        if (c.eof()) {
            fail(c, "tag <" + node.name + "> sem fechamento");
        }
        if (c.startsWith("</")) {
            c.advance(2);
            const std::string closing = readName(c);
            skipWhitespace(c);
            if (c.peek() != '>') {
                fail(c, "esperava '>' em </" + closing + ">");
            }
            c.advance();
            if (closing != node.name) {
                fail(c, "</" + closing + "> fecha <" + node.name + ">");
            }
            break;
        }
        if (c.startsWith("<!--")) {
            const std::size_t end = c.src.find("-->", c.i + 4);
            if (end == std::string::npos) {
                fail(c, "comentario sem '-->'");
            }
            c.i = end + 3;
            continue;
        }
        if (c.peek() == '<') {
            node.children.push_back(parseElement(c));
            continue;
        }
        const std::size_t start = c.i;
        while (!c.eof() && c.peek() != '<') {
            c.advance();
        }
        rawText.append(c.src, start, c.i - start);
    }

    node.text = decodeEntities(rawText);
    return node;
}

Node parseDocument(const std::string& src) {
    Cursor c{src, 0};

    // BOM de editor Windows (Bloco de Notas, VS Code "UTF-8 with BOM").
    if (src.compare(0, 3, "\xEF\xBB\xBF") == 0) {
        c.i = 3;
    }

    skipMisc(c);
    if (c.eof()) {
        fail(c, "arquivo vazio");
    }
    Node root = parseElement(c);
    skipMisc(c);
    if (!c.eof()) {
        fail(c, "conteudo depois do elemento raiz");
    }
    return root;
}

// ---------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------

std::string trimmed(const std::string& s) {
    const std::size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) {
        return {};
    }
    const std::size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

void dump(const Node& node, int depth = 0) {
    const std::string pad(static_cast<std::size_t>(depth) * 2, ' ');
    std::cout << pad << '<' << node.name;
    for (const auto& [key, value] : node.attrs) {
        std::cout << ' ' << key << "=\"" << value << '"';
    }
    std::cout << ">\n";

    const std::string text = trimmed(node.text);
    if (!text.empty()) {
        std::cout << pad << "  texto: " << text.substr(0, 70);
        if (text.size() > 70) {
            std::cout << "... (" << text.size() << " bytes)";
        }
        std::cout << '\n';
    }

    for (const Node& child : node.children) {
        dump(child, depth + 1);
    }
}

std::string attrOr(const Node& node, std::string_view key, const char* fallback = "?") {
    const std::string* value = node.attr(key);
    return value != nullptr ? *value : fallback;
}

int attrInt(const Node& node, std::string_view key, int fallback) {
    const std::string* value = node.attr(key);
    if (value == nullptr || value->empty()) {
        return fallback;
    }
    try {
        return std::stoi(*value);
    } catch (const std::exception&) {
        return fallback;
    }
}

std::optional<std::string> readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::nullopt;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// ---------------------------------------------------------------------
// Tilesets: o mapa aponta para um .tsx, o .tsx aponta para a imagem
// ---------------------------------------------------------------------

struct TilesetInfo {
    std::string name;
    int firstgid = 1;
    int tileWidth = 16;
    int tileHeight = 16;
    int tileCount = 0;
    int columns = 0;
    std::string image;
};

TilesetInfo loadTileset(const std::filesystem::path& mapDir, const Node& element) {
    TilesetInfo info;
    info.firstgid = attrInt(element, "firstgid", 1);

    // O tileset pode ser externo (<tileset source="x.tsx"/>) ou embutido
    // no mapa (<tileset> com <image> dentro). Os dois existem no Tiled.
    Node root = element;
    std::filesystem::path tsxDir = mapDir;

    if (const std::string* source = element.attr("source")) {
        const std::filesystem::path tsxPath = (mapDir / *source).lexically_normal();
        tsxDir = tsxPath.parent_path();
        const auto text = readFile(tsxPath.string());
        if (!text) {
            throw std::runtime_error("nao abriu o tileset '" + tsxPath.string() +
                                     "' (source='" + *source + "' no mapa)");
        }
        root = parseDocument(*text);
    }

    info.name = attrOr(root, "name");
    info.tileWidth = attrInt(root, "tilewidth", 16);
    info.tileHeight = attrInt(root, "tileheight", 16);
    info.tileCount = attrInt(root, "tilecount", 0);
    info.columns = attrInt(root, "columns", 0);

    if (const Node* image = root.child("image")) {
        info.image = attrOr(*image, "source");
    }

    (void)tsxDir; // so seria usado para abrir a imagem; o lab nao desenha
    return info;
}

// ---------------------------------------------------------------------
// CSV e GID
// ---------------------------------------------------------------------

// O Tiled grava "1,2,3,\n4,5,6" (com virgula final). Qualquer caractere
// que nao seja digito separa numeros, entao virgula, espaco e quebra de
// linha funcionam sem caso especial.
std::vector<int> parseCsv(const std::string& csv) {
    std::vector<int> cells;
    std::string digits;

    const auto flush = [&]() {
        if (!digits.empty()) {
            cells.push_back(std::stoi(digits));
            digits.clear();
        }
    };

    for (const char ch : csv) {
        if (ch >= '0' && ch <= '9') {
            digits += ch;
        } else {
            flush();
        }
    }
    flush();
    return cells;
}

struct Resolved {
    int tileset = -1; // indice em `sets`; -1 = vazio ou desconhecido
    int local = -1;
};

Resolved resolveGid(std::uint32_t raw, const std::vector<TilesetInfo>& sets) {
    raw &= 0x0FFFFFFFu; // tira espelho/rotacao dos bits altos
    if (raw == 0) {
        return {};
    }

    // Vale o tileset de MAIOR firstgid que ainda seja <= gid.
    int best = -1;
    for (int i = 0; i < static_cast<int>(sets.size()); ++i) {
        if (sets[i].firstgid <= static_cast<int>(raw) &&
            (best < 0 || sets[i].firstgid > sets[best].firstgid)) {
            best = i;
        }
    }
    if (best < 0) {
        return {};
    }
    return {best, static_cast<int>(raw) - sets[best].firstgid};
}

void printGrid(const std::vector<int>& gids, int width, int height,
               const std::vector<TilesetInfo>& sets) {
    std::map<int, int> counts; // -1 = vazio, -2 = gid sem tileset
    int outOfRange = 0;

    std::cout << "grade (id local; '.' = vazio, '?' = gid sem tileset):\n";
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const auto gid = static_cast<std::uint32_t>(gids[static_cast<std::size_t>(y) * width + x]);
            if (gid == 0) {
                std::cout << " .";
                ++counts[-1];
                continue;
            }

            const Resolved r = resolveGid(gid, sets);
            if (r.tileset < 0) {
                std::cout << " ?";
                ++counts[-2];
                continue;
            }
            if (r.local >= sets[r.tileset].tileCount) {
                ++outOfRange;
            }
            std::cout << std::setw(2) << r.local;
            ++counts[r.local];
        }
        std::cout << '\n';
    }

    std::cout << "ids locais:";
    for (const auto& [id, n] : counts) {
        if (id == -1) {
            std::cout << " vazio=" << n;
        } else if (id == -2) {
            std::cout << " sem-tileset=" << n;
        } else {
            std::cout << ' ' << id << '=' << n;
        }
    }
    std::cout << '\n';
    if (outOfRange > 0) {
        std::cout << "ATENCAO: " << outOfRange
                  << " celulas com id local >= tilecount do tileset\n";
    }
}

// ---------------------------------------------------------------------
// Teste das entidades
// ---------------------------------------------------------------------

bool checkEntities() {
    struct Case {
        const char* in;
        const char* want;
    };
    const Case cases[] = {
        {"casa &amp; quintal", "casa & quintal"},
        {"&lt;tag&gt;", "<tag>"},
        {"aspas &quot;x&quot;", "aspas \"x\""},
        {"it&apos;s", "it's"},
        {"sem entidade", "sem entidade"},
    };

    int ok = 0;
    for (const Case& c : cases) {
        if (decodeEntities(c.in) == c.want) {
            ++ok;
        } else {
            std::cout << "  falhou: \"" << c.in << "\" -> \"" << decodeEntities(c.in)
                      << "\" (esperado \"" << c.want << "\")\n";
        }
    }

    const int total = static_cast<int>(std::size(cases));
    std::cout << "entidades: " << ok << '/' << total << '\n';
    return ok == total;
}

} // namespace

int main(int argc, char** argv) {
    const std::string path = argc > 1 ? argv[1] : "assets/maps/map.tmx";

    const auto xml = readFile(path);
    if (!xml) {
        std::cerr << "nao abriu '" << path << "' (rode da raiz do projeto)\n";
        return 1;
    }
    std::cout << "arquivo: " << path << " (" << xml->size() << " bytes)\n\n";

    try {
        const Node map = parseDocument(*xml);
        if (map.name != "map") {
            throw std::runtime_error("raiz <" + map.name + ">, esperava <map>");
        }

        const int width = attrInt(map, "width", 0);
        const int height = attrInt(map, "height", 0);
        const int tileW = attrInt(map, "tilewidth", 0);
        const int tileH = attrInt(map, "tileheight", 0);
        std::cout << "mapa: " << width << 'x' << height << ", tiles de " << tileW
                  << 'x' << tileH << '\n';

        // Arvore (prova de que o tokenizer leu tudo).
        dump(map);
        std::cout << '\n';

        const std::filesystem::path mapDir = std::filesystem::path(path).parent_path();

        std::vector<TilesetInfo> tilesets;
        for (const Node& child : map.children) {
            if (child.name == "tileset") {
                tilesets.push_back(loadTileset(mapDir, child));
            }
        }
        for (const TilesetInfo& ts : tilesets) {
            std::cout << "tileset " << ts.name << ": firstgid=" << ts.firstgid << ", "
                      << ts.tileCount << " tiles, " << ts.columns << " colunas, imagem "
                      << ts.image << '\n';
        }

        int layerCount = 0;
        for (const Node& layer : map.children) {
            if (layer.name != "layer") {
                continue;
            }
            ++layerCount;

            const int lw = attrInt(layer, "width", width);
            const int lh = attrInt(layer, "height", height);
            const Node* data = layer.child("data");
            if (data == nullptr) {
                std::cout << "\ncamada \"" << attrOr(layer, "name") << "\" sem <data>\n";
                continue;
            }
            const std::string encoding = attrOr(*data, "encoding");
            if (encoding != "csv") {
                std::cout << "\ncamada \"" << attrOr(layer, "name") << "\": encoding '"
                          << encoding << "' nao suportado (no Tiled, escolha CSV)\n";
                continue;
            }

            const std::vector<int> gids = parseCsv(data->text);
            const auto expected = static_cast<std::size_t>(lw) * static_cast<std::size_t>(lh);

            std::cout << "\ncamada \"" << attrOr(layer, "name") << "\": " << gids.size()
                      << " celulas (esperado " << expected << ")\n";
            if (gids.size() != expected) {
                std::cout << "CONTAGEM ERRADA: o CSV nao bate com width*height\n";
                continue;
            }

            printGrid(gids, lw, lh, tilesets);
        }

        std::cout << "\ncamadas de tile: " << layerCount << '\n';
    } catch (const std::exception& error) {
        std::cerr << "erro: " << error.what() << '\n';
        return 1;
    }

    std::cout << '\n';
    checkEntities();
    return 0;
}
