#include "PlanoEdificio.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {

struct P3 { float x, y, z; };
using Grupo = std::vector<VerticeEdificio>;

// Cuadrilatero a-b-c-d en sentido antihorario visto desde la normal.
void cuad(Grupo& g, P3 a, P3 b, P3 c, P3 d, P3 n, float u0, float u1, float v0, float v1) {
    auto vert = [&](P3 p, float u, float v) {
        g.push_back({p.x, p.y, p.z, n.x, n.y, n.z, u, v});
    };
    vert(a, u0, v0); vert(b, u1, v0); vert(c, u1, v1);
    vert(a, u0, v0); vert(c, u1, v1); vert(d, u0, v1);
}

}  // namespace

void PlanoEdificio::cargar(const std::string& ruta) {
    std::ifstream archivo(ruta);
    if (!archivo) throw std::runtime_error("No se pudo abrir " + ruta);

    paredes_.clear(); losas_.clear(); modoCara_.clear();
    std::string linea;
    int numero = 0;
    while (std::getline(archivo, linea)) {
        ++numero;
        linea = linea.substr(0, linea.find('#'));
        std::istringstream in(linea);
        std::string clave;
        if (!(in >> clave)) continue;
        bool ok = true;

        if (clave == "escala")           ok = bool(in >> escala_);
        else if (clave == "centro")      ok = bool(in >> cx_ >> cy_);
        else if (clave == "altura")      ok = bool(in >> altura_);
        else if (clave == "puerta_alto") ok = bool(in >> puertaAlto_);
        else if (clave == "modo")        ok = bool(in >> modo_);
        else if (clave == "textura") {            // textura M38_S estirar
            std::string cara, modo;
            ok = bool(in >> cara >> modo);
            if (ok) modoCara_[cara] = modo;
        } else if (clave == "losa") {
            // "losa 0.2" = grosor; "losa 2 x1 y1 x2 y2" = rectangulo
            std::vector<float> n;
            for (float f; in >> f;) n.push_back(f);
            if (n.size() == 1) losa_ = n[0];
            else if (n.size() == 5) losas_.push_back({int(n[0]), n[1], n[2], n[3], n[4]});
            else ok = false;
        } else if (clave == "pared") {
            Pared p;
            ok = bool(in >> p.piso >> p.id >> p.x1 >> p.y1 >> p.x2 >> p.y2 >> p.grosor);
            ok = ok && (p.x1 == p.x2) != (p.y1 == p.y2);
            if (p.x1 > p.x2) std::swap(p.x1, p.x2);
            if (p.y1 > p.y2) std::swap(p.y1, p.y2);
            std::string extra;
            while (ok && in >> extra) {
                Puerta d{};
                ok = extra == "puerta" && bool(in >> d.desde >> d.hasta) && d.desde < d.hasta;
                if (ok) p.puertas.push_back(d);
            }
            std::sort(p.puertas.begin(), p.puertas.end(),
                      [](const Puerta& a, const Puerta& b) { return a.desde < b.desde; });
            if (ok) paredes_.push_back(p);
        } else {
            ok = false;
        }

        if (!ok) throw std::runtime_error(ruta + ": linea " + std::to_string(numero) + " no valida");
    }
}

// Evita huecos en las esquinas y caras superpuestas (z-fighting):
// en una esquina la pared horizontal se alarga y la vertical se recorta;
// en una union en T la pared que llega se recorta contra la que pasa.
float PlanoEdificio::ajusteExtremo(const Pared& p, bool inicio) const {
    const bool h = p.horizontal();
    const float px = inicio ? p.x1 : p.x2, py = inicio ? p.y1 : p.y2;
    bool continua = false, antes = false, despues = false;
    float grosorPerp = 0;

    for (const Pared& q : paredes_) {
        if (&q == &p || q.piso != p.piso) continue;
        const bool toca = px >= q.x1 && px <= q.x2 && py >= q.y1 && py <= q.y2;
        if (!toca) continue;
        if (q.horizontal() == h) {
            const float lejos = h ? (inicio ? q.x1 : q.x2) : (inicio ? q.y1 : q.y2);
            const float aqui = h ? px : py;
            if (inicio ? lejos < aqui : lejos > aqui) continua = true;
        } else {
            grosorPerp = std::max(grosorPerp, q.grosor);
            if (h) { antes |= q.y1 < py; despues |= q.y2 > py; }
            else   { antes |= q.x1 < px; despues |= q.x2 > px; }
        }
    }
    if (grosorPerp == 0) return 0;
    const bool perpPasa = antes && despues;
    const float medio = grosorPerp / 2;
    if (h) return continua ? 0 : (perpPasa ? -medio : medio);
    return (continua && !perpPasa) ? 0 : -medio;
}

std::map<std::string, std::vector<VerticeEdificio>> PlanoEdificio::generar() const {
    std::map<std::string, Grupo> grupos;

    for (const Pared& p : paredes_) {
        const bool h = p.horizontal();
        const float centro = h ? cx_ : cy_;
        // "s" es la coordenada a lo largo de la pared y "t" la transversal (metros).
        const float ajIni = ajusteExtremo(p, true), ajFin = ajusteExtremo(p, false);
        const float ini = ((h ? p.x1 : p.y1) - centro) * escala_ - ajIni;
        const float fin = ((h ? p.x2 : p.y2) - centro) * escala_ + ajFin;
        const float eje = ((h ? p.y1 : p.x1) - (h ? cy_ : cx_)) * escala_;
        const float t0 = eje - p.grosor / 2, t1 = eje + p.grosor / 2;
        const float base = alturaBase(p.piso), techo = base + altura_;

        auto punto = [&](float s, float y, float t) { return h ? P3{s, y, t} : P3{t, y, s}; };

        // Caja de la pared entre s=a..b y y=y0..y1
        auto tramo = [&](float a, float b, float y0, float y1) {
            if (b - a < 1e-4f || y1 - y0 < 1e-4f) return;
            for (int lado = 0; lado < 2; ++lado) {     // 0: norte/oeste, 1: sur/este
                const std::string cara = p.id + (h ? (lado ? "_S" : "_N") : (lado ? "_E" : "_O"));
                const auto it = modoCara_.find(cara);
                const std::string& modo = it != modoCara_.end() ? it->second : modo_;
                const float ancho = modo == "estirar" ? fin - ini : altura_;
                const float t = lado ? t1 : t0;
                const float signo = lado ? 1.0f : -1.0f;
                const P3 n = h ? P3{0, 0, signo} : P3{signo, 0, 0};
                // Izquierda y derecha segun quien mira la cara (la foto no sale en espejo).
                const bool creceDerecha = h ? lado == 1 : lado == 0;
                const float izq = creceDerecha ? a : b, der = creceDerecha ? b : a;
                const float origen = creceDerecha ? ini : fin;
                cuad(grupos[cara],
                     punto(izq, y0, t), punto(der, y0, t), punto(der, y1, t), punto(izq, y1, t), n,
                     std::fabs(izq - origen) / ancho, std::fabs(der - origen) / ancho,
                     (y0 - base) / altura_, (y1 - base) / altura_);
            }
            Grupo& c = grupos["canto"];
            // Tapas de los extremos. El orden depende del eje para que miren hacia fuera.
            const P3 menos = h ? P3{-1, 0, 0} : P3{0, 0, -1};
            const P3 mas = h ? P3{1, 0, 0} : P3{0, 0, 1};
            const float ta = h ? t0 : t1, tb = h ? t1 : t0;
            // Un extremo recortado queda pegado a otra pared: su tapa no se dibuja.
            if (!(a == ini && ajIni < 0))
                cuad(c, punto(a, y0, ta), punto(a, y0, tb), punto(a, y1, tb), punto(a, y1, ta), menos, 0, 1, 0, 1);
            if (!(b == fin && ajFin < 0))
                cuad(c, punto(b, y0, tb), punto(b, y0, ta), punto(b, y1, ta), punto(b, y1, tb), mas, 0, 1, 0, 1);
            // Cara superior
            cuad(c, punto(a, y1, tb), punto(b, y1, tb), punto(b, y1, ta), punto(a, y1, ta), {0, 1, 0}, 0, 1, 0, 1);
            // Cara inferior (solo se ve en los dinteles)
            if (y0 > base)
                cuad(c, punto(a, y0, ta), punto(b, y0, ta), punto(b, y0, tb), punto(a, y0, tb), {0, -1, 0}, 0, 1, 0, 1);
        };

        float cursor = ini;
        for (const Puerta& d : p.puertas) {
            const float a = std::max((d.desde - centro) * escala_, cursor);
            const float b = std::min((d.hasta - centro) * escala_, fin);
            if (b <= a) continue;
            tramo(cursor, a, base, techo);
            tramo(a, b, base + puertaAlto_, techo);   // dintel
            cursor = b;
        }
        tramo(cursor, fin, base, techo);
    }

    for (const Losa& l : losas_) {
        const float x0 = (l.x1 - cx_) * escala_, x1 = (l.x2 - cx_) * escala_;
        const float z0 = (l.y1 - cy_) * escala_, z1 = (l.y2 - cy_) * escala_;
        const float y = alturaBase(l.piso);
        // Cara de arriba: textura de 1 x 1 m
        cuad(grupos["piso"], {x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0}, {0, 1, 0},
             x0, x1, -z1, -z0);
        if (l.piso > 1) {   // techo del piso de abajo
            const float yb = y - losa_;
            cuad(grupos["canto"], {x0, yb, z0}, {x1, yb, z0}, {x1, yb, z1}, {x0, yb, z1}, {0, -1, 0},
                 0, 1, 0, 1);
        }
    }
    return grupos;
}
