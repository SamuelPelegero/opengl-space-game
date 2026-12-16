/***************************************************
*	TrabajoFinal.cpp
*
* 	Imagenes necesarias:
*	plataforma.jpg, meteorito.jpg, espacio.jpg, cabina.png (con canal alfa)
*
*	Controles:
*	  raton         : cabeceo y guinada
*	  boton izq / ESPACIO : disparar
*	  a / z         : acelerar / frenar
*	  q / e         : alabeo izquierda / derecha
*	  h             : salto hiperespacial
*	  l             : focos de la nave on/off
*	  c             : cabina visible/invisible
*	  t             : camara 1a / 3a persona
*	  m             : minimapa on/off
*	  v             : vista general (god view) on/off
*	  ESC           : salir
***************************************************/
#define PROYECTO "Trabajo Final"

#include <iostream>
#include <cstdlib>
#include <cstdio>
#include <cmath>
#include <ctime>
#include <algorithm>
#include <codebase.h>
#include <freeimage/FreeImage.h>

#ifndef GL_BGRA_EXT
#define GL_BGRA_EXT 0x80E1
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

using namespace std;
using namespace cb;

const int DIM_ESPACIO = 40;
const int CELDAS_LADO = 200;
const float Z0 = 1.0f;
const float FOV = 60.0f;
const float GRADOS2PIXEL = 0.2f;
const float V_MAX = 10.0f;
const float INCREMENTO_V = 1.0f;
const int NUM_METEORITOS = 60;
const float REP_PLATAFORMA = 6.0f;
const float PI_F = 3.14159265f;

// Extras
const int MAX_BALAS = 40;
const int MAX_EXPLOSIONES = 20;
const float V_BALA = 50.0f;
const float CADENCIA = 0.2f;        // s entre disparos
const float VEL_ALABEO = 90.0f;     // grados/s
const float DUR_SALTO = 0.8f;       // s
const float RADIO_NAVE = 0.4f;

static GLint malla;
static GLint plata;

static bool vistaGeneral = false;
static bool terceraPersona = false;
static bool minimapaOn = true;

static Sistema3d camara(Vec3(1, 0, 0),    // u 
	Vec3(0, 0, 1),						  // v
	Vec3(0, -1, 0),						  // w
	Vec3(0, 0, Z0));					  // e

static bool primeraVez = true;

static float velocidad = 0;
static int tAnterior = 0;

static bool focosOn = true;
static bool cabinaOn = true;

enum { TEX_PLATAFORMA = 0, TEX_METEORITO, TEX_ESPACIO, TEX_CABINA, NUM_TEX };
static GLuint tex[NUM_TEX];

// Estado del juego / efectos
static bool alabeoIzq = false, alabeoDer = false;
static int   puntos = 0;
static float escudo = 100.0f;
static float invulnerable = 0.0f;
static float flashDanio = 0.0f;
static float enfriamiento = 0.0f;
static int   ladoDisparo = 0;
static float saltoT = -1.0f;        // <0: inactivo
static bool  saltoHecho = false;

struct Meteorito {
	float pos[3];
	float vel[3];
	float eje[3];
	float angulo;
	float velAng;
	float esc[3];
	int   tipo;
};
static Meteorito meteoritos[NUM_METEORITOS];

struct Bala {
	float pos[3];
	float vel[3];
	float vida;
	bool  activa;
};
static Bala balas[MAX_BALAS];

struct Explosion {
	float pos[3];
	float t, dur, radio;
	bool  activa;
};
static Explosion explosiones[MAX_EXPLOSIONES];

// Un material distinto por tipo de meteorito
static const GLfloat coloresMeteorito[4][4] = {
	{ 0.80f, 0.80f, 0.80f, 1.0f },
	{ 0.95f, 0.70f, 0.55f, 1.0f },
	{ 0.60f, 0.70f, 0.95f, 1.0f },
	{ 0.70f, 0.95f, 0.70f, 1.0f }
};

static float aleatorio(float a, float b)
{
	return a + (b - a) * (float(rand()) / RAND_MAX);
}

static float radioMeteorito(const Meteorito& m)
{
	return 1.8f * max(m.esc[0], max(m.esc[1], m.esc[2]));
}

// Radio usado para las colisiones (mas ajustado que el de las paredes)
static float radioColision(const Meteorito& m)
{
	return 0.8f * radioMeteorito(m);
}

// Crea (o recrea) un meteorito lejos de la nave
void iniciarMeteorito(Meteorito& m, float distMin)
{
	const float h = DIM_ESPACIO / 2.0f;
	Vec3 e = camara.geto();

	m.tipo = rand() % 4;
	float base = aleatorio(0.4f, 1.4f);
	for (int k = 0; k < 3; k++) m.esc[k] = base * aleatorio(0.7f, 1.3f);
	float r = radioMeteorito(m);

	// Posicion aleatoria dentro del espacio y lejos de la nave
	do {
		m.pos[0] = aleatorio(-h + r, h - r);
		m.pos[1] = aleatorio(-h + r, h - r);
		m.pos[2] = aleatorio(r, DIM_ESPACIO - r);
	} while ((m.pos[0] - e.x) * (m.pos[0] - e.x) +
		(m.pos[1] - e.y) * (m.pos[1] - e.y) +
		(m.pos[2] - e.z) * (m.pos[2] - e.z) < distMin * distMin);

	// Movimiento propio
	for (int k = 0; k < 3; k++) {
		m.vel[k] = aleatorio(-2.0f, 2.0f);
		m.eje[k] = aleatorio(-1.0f, 1.0f);
	}
	if (m.eje[0] == 0 && m.eje[1] == 0 && m.eje[2] == 0) m.eje[2] = 1;
	m.angulo = aleatorio(0.0f, 360.0f);
	m.velAng = aleatorio(-60.0f, 60.0f);
}

void crearMeteoritos()
{
	for (int i = 0; i < NUM_METEORITOS; i++)
		iniciarMeteorito(meteoritos[i], 6.0f);
}

void actualizarMeteoritos(float dt)
{
	const float h = DIM_ESPACIO / 2.0f;

	for (int i = 0; i < NUM_METEORITOS; i++) {
		Meteorito& m = meteoritos[i];
		float r = radioMeteorito(m);
		float lo[3] = { -h + r, -h + r, r };
		float hi[3] = { h - r, h - r, DIM_ESPACIO - r };

		for (int k = 0; k < 3; k++) {
			m.pos[k] += m.vel[k] * dt;
			// Rebote contra las paredes del espacio
			if (m.pos[k] < lo[k]) { m.pos[k] = lo[k]; m.vel[k] = -m.vel[k]; }
			if (m.pos[k] > hi[k]) { m.pos[k] = hi[k]; m.vel[k] = -m.vel[k]; }
		}
		m.angulo += m.velAng * dt;
	}
}

// Choques entre meteoritos: se tratan como esferas de igual masa
void colisionesMeteoritos()
{
	for (int i = 0; i < NUM_METEORITOS; i++) {
		for (int j = i + 1; j < NUM_METEORITOS; j++) {
			Meteorito& a = meteoritos[i];
			Meteorito& b = meteoritos[j];
			float dx = b.pos[0] - a.pos[0];
			float dy = b.pos[1] - a.pos[1];
			float dz = b.pos[2] - a.pos[2];
			float rr = radioColision(a) + radioColision(b);
			float d2 = dx * dx + dy * dy + dz * dz;
			if (d2 >= rr * rr) continue;

			float d = sqrt(d2);
			if (d < 1e-4f) { dx = 1; dy = 0; dz = 0; d = 1; }
			float n[3] = { dx / d, dy / d, dz / d };

			// Separar
			float sep = (rr - d) / 2.0f;
			for (int k = 0; k < 3; k++) {
				a.pos[k] -= n[k] * sep;
				b.pos[k] += n[k] * sep;
			}
			// Intercambiar la componente de velocidad segun la normal
			float vrel = (a.vel[0] - b.vel[0]) * n[0] + (a.vel[1] - b.vel[1]) * n[1]
				+ (a.vel[2] - b.vel[2]) * n[2];
			if (vrel > 0) {
				for (int k = 0; k < 3; k++) {
					a.vel[k] -= vrel * n[k];
					b.vel[k] += vrel * n[k];
				}
			}
		}
	}
}

void dibujarMeteorito(const Meteorito& m)
{
	glMaterialfv(GL_FRONT, GL_DIFFUSE, coloresMeteorito[m.tipo]);

	glPushMatrix();
	glTranslatef(m.pos[0], m.pos[1], m.pos[2]);
	glRotatef(m.angulo, m.eje[0], m.eje[1], m.eje[2]);
	glScalef(m.esc[0], m.esc[1], m.esc[2]);

	switch (m.tipo) {
	case 0: glutSolidSphere(1.0, 20, 20); break;
	case 1: glutSolidIcosahedron(); break;
	case 2: glutSolidDodecahedron(); break;
	case 3: glutSolidOctahedron(); break;
	}
	glPopMatrix();
}

void dibujarMeteoritos()
{
	// Material de los meteoritos (el difuso depende del tipo)
	GLfloat especular[] = { 0.2f, 0.2f, 0.2f, 1.0f };
	glMaterialfv(GL_FRONT, GL_SPECULAR, especular);
	glMaterialf(GL_FRONT, GL_SHININESS, 10);

	// Textura combinada con la iluminacion
	glBindTexture(GL_TEXTURE_2D, tex[TEX_METEORITO]);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glEnable(GL_TEXTURE_GEN_S);
	glEnable(GL_TEXTURE_GEN_T);

	for (int i = 0; i < NUM_METEORITOS; i++)
		dibujarMeteorito(meteoritos[i]);

	glDisable(GL_TEXTURE_GEN_S);
	glDisable(GL_TEXTURE_GEN_T);
}

/***************** Explosiones y disparos *****************/

void crearExplosion(const float p[3], float radio)
{
	int idx = 0;
	for (int i = 0; i < MAX_EXPLOSIONES; i++)
		if (!explosiones[i].activa) { idx = i; break; }

	Explosion& e = explosiones[idx];
	for (int k = 0; k < 3; k++) e.pos[k] = p[k];
	e.t = 0;
	e.dur = 0.8f;
	e.radio = radio;
	e.activa = true;
}

void actualizarExplosiones(float dt)
{
	for (int i = 0; i < MAX_EXPLOSIONES; i++) {
		if (!explosiones[i].activa) continue;
		explosiones[i].t += dt;
		if (explosiones[i].t >= explosiones[i].dur) explosiones[i].activa = false;
	}
}

void dibujarExplosiones()
{
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_LIGHTING);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	for (int i = 0; i < MAX_EXPLOSIONES; i++) {
		const Explosion& e = explosiones[i];
		if (!e.activa) continue;
		float k = e.t / e.dur;               // 0..1
		float r = e.radio * (0.3f + 1.2f * k);
		float alfa = 1.0f - k;

		glPushMatrix();
		glTranslatef(e.pos[0], e.pos[1], e.pos[2]);
		glColor4f(1.0f, 0.5f - 0.4f * k, 0.05f, 0.6f * alfa);
		glutSolidSphere(r, 14, 14);
		glColor4f(1.0f, 0.95f, 0.5f, 0.9f * alfa);
		glutSolidSphere(r * 0.6f, 12, 12);
		glPopMatrix();
	}

	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glEnable(GL_LIGHTING);
	glEnable(GL_TEXTURE_2D);
	glColor4f(1, 1, 1, 1);
}

void disparar()
{
	if (enfriamiento > 0) return;
	enfriamiento = CADENCIA;

	int idx = -1;
	for (int i = 0; i < MAX_BALAS; i++)
		if (!balas[i].activa) { idx = i; break; }
	if (idx < 0) return;

	Vec3 e = camara.geto();
	Vec3 u = camara.getu();
	Vec3 v = camara.getv();
	Vec3 w = camara.getw();

	// Cañones en las alas, alternando izquierda/derecha
	float lado = (ladoDisparo++ % 2 == 0) ? -0.5f : 0.5f;
	float p[3] = { e.x + u.x * lado - v.x * 0.1f - w.x * 0.8f,
				   e.y + u.y * lado - v.y * 0.1f - w.y * 0.8f,
				   e.z + u.z * lado - v.z * 0.1f - w.z * 0.8f };

	// Las balas convergen en un punto 30 unidades por delante (mirilla)
	float t[3] = { e.x - w.x * 30.0f, e.y - w.y * 30.0f, e.z - w.z * 30.0f };
	float d[3] = { t[0] - p[0], t[1] - p[1], t[2] - p[2] };
	float len = sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);

	Bala& b = balas[idx];
	for (int k = 0; k < 3; k++) {
		b.pos[k] = p[k];
		b.vel[k] = d[k] / len * V_BALA;
	}
	b.vida = 2.0f;
	b.activa = true;
}

void actualizarBalas(float dt)
{
	const float h = DIM_ESPACIO / 2.0f;
	const int SUB = 4;                       // subpasos para no atravesar meteoritos

	for (int i = 0; i < MAX_BALAS; i++) {
		Bala& b = balas[i];
		if (!b.activa) continue;

		b.vida -= dt;
		if (b.vida <= 0) { b.activa = false; continue; }

		for (int s = 0; s < SUB && b.activa; s++) {
			for (int k = 0; k < 3; k++) b.pos[k] += b.vel[k] * dt / SUB;

			if (fabs(b.pos[0]) > h || fabs(b.pos[1]) > h ||
				b.pos[2] < 0 || b.pos[2] > DIM_ESPACIO) {
				b.activa = false;
				break;
			}

			for (int j = 0; j < NUM_METEORITOS; j++) {
				Meteorito& m = meteoritos[j];
				float dx = b.pos[0] - m.pos[0];
				float dy = b.pos[1] - m.pos[1];
				float dz = b.pos[2] - m.pos[2];
				float r = radioColision(m);
				if (dx * dx + dy * dy + dz * dz < r * r) {
					crearExplosion(m.pos, radioMeteorito(m));
					iniciarMeteorito(m, 12.0f);     // reaparece lejos
					b.activa = false;
					puntos++;
					break;
				}
			}
		}
	}
}

void dibujarBalas()
{
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_LIGHTING);
	glColor3f(0.3f, 1.0f, 1.0f);
	for (int i = 0; i < MAX_BALAS; i++) {
		if (!balas[i].activa) continue;
		glPushMatrix();
		glTranslatef(balas[i].pos[0], balas[i].pos[1], balas[i].pos[2]);
		glutSolidSphere(0.12, 8, 8);
		glPopMatrix();
	}
	glEnable(GL_LIGHTING);
	glEnable(GL_TEXTURE_2D);
	glColor4f(1, 1, 1, 1);
}

/***************** Nave *****************/

// Deja la matriz actual en el sistema de referencia de la nave
void multMatrizNave()
{
	Vec3 u = camara.getu();
	Vec3 v = camara.getv();
	Vec3 w = camara.getw();
	Vec3 e = camara.geto();
	GLfloat m[16] = { u.x, u.y, u.z, 0,
					  v.x, v.y, v.z, 0,
					  w.x, w.y, w.z, 0,
					  e.x, e.y, e.z, 1 };
	glMultMatrixf(m);
}

// Modelo sencillo de la nave (se ve en 3a persona y en la vista general)
void dibujarNave()
{
	GLfloat cuerpo[] = { 0.55f, 0.60f, 0.70f, 1.0f };
	GLfloat cristal[] = { 0.2f, 0.5f, 0.9f, 1.0f };

	glDisable(GL_TEXTURE_2D);
	glPushMatrix();
	multMatrizNave();

	glMaterialfv(GL_FRONT, GL_DIFFUSE, cuerpo);
	glMaterialfv(GL_FRONT, GL_SPECULAR, BLANCO);
	glMaterialf(GL_FRONT, GL_SHININESS, 60);

	// Fuselaje (la punta del cono apunta hacia -z local = delante)
	glPushMatrix();
	glTranslatef(0, 0, 0.5f);
	glRotatef(180, 1, 0, 0);
	glutSolidCone(0.3, 1.2, 16, 4);
	glPopMatrix();

	// Alas
	glPushMatrix();
	glScalef(1.2f, 0.05f, 0.5f);
	glutSolidCube(1.0);
	glPopMatrix();

	// Aleta
	glPushMatrix();
	glTranslatef(0, 0.15f, 0.4f);
	glScalef(0.05f, 0.3f, 0.3f);
	glutSolidCube(1.0);
	glPopMatrix();

	// Cabina
	glMaterialfv(GL_FRONT, GL_DIFFUSE, cristal);
	glPushMatrix();
	glTranslatef(0, 0.1f, -0.05f);
	glutSolidSphere(0.15, 12, 12);
	glPopMatrix();

	// Focos (puntos brillantes si estan encendidos)
	if (focosOn) {
		glDisable(GL_LIGHTING);
		glColor3f(1, 1, 0.7f);
		glPushMatrix(); glTranslatef(-0.5f, 0, 0); glutSolidSphere(0.06, 8, 8); glPopMatrix();
		glPushMatrix(); glTranslatef(0.5f, 0, 0); glutSolidSphere(0.06, 8, 8); glPopMatrix();
		glEnable(GL_LIGHTING);
	}

	glPopMatrix();
	glEnable(GL_TEXTURE_2D);
	glColor4f(1, 1, 1, 1);
}

// Marca grande y brillante de la nave para el minimapa
void dibujarMarcaNave()
{
	glDisable(GL_TEXTURE_2D);
	glDisable(GL_LIGHTING);
	glColor3f(1.0f, 1.0f, 0.0f);
	glPushMatrix();
	multMatrizNave();
	glScalef(3, 3, 3);
	glRotatef(180, 1, 0, 0);
	glutSolidCone(0.5, 1.5, 12, 2);
	glPopMatrix();
	glEnable(GL_LIGHTING);
	glEnable(GL_TEXTURE_2D);
	glColor4f(1, 1, 1, 1);
}

void limitarNave(Vec3& e)
{
	const float h = DIM_ESPACIO / 2.0f - 0.5f;
	e.x = max(-h, min(h, e.x));
	e.y = max(-h, min(h, e.y));
	e.z = max(0.5f, min(DIM_ESPACIO - 0.5f, e.z));
}

// Salto hiperespacial: aparece en un punto libre al azar
void teletransportar()
{
	const float h = DIM_ESPACIO / 2.0f - 2.0f;
	for (int intento = 0; intento < 200; intento++) {
		float x = aleatorio(-h, h);
		float y = aleatorio(-h, h);
		float z = aleatorio(2.0f, DIM_ESPACIO - 2.0f);
		bool libre = true;
		for (int i = 0; i < NUM_METEORITOS && libre; i++) {
			const Meteorito& m = meteoritos[i];
			float d2 = (x - m.pos[0]) * (x - m.pos[0]) + (y - m.pos[1]) * (y - m.pos[1])
				+ (z - m.pos[2]) * (z - m.pos[2]);
			float r = radioMeteorito(m) + 3.0f;
			if (d2 < r * r) libre = false;
		}
		if (libre) { camara.seto(Vec3(x, y, z)); return; }
	}
}

void colisionNave(float dt)
{
	if (invulnerable > 0) invulnerable -= dt;
	if (flashDanio > 0) flashDanio -= dt;

	Vec3 e = camara.geto();
	for (int i = 0; i < NUM_METEORITOS; i++) {
		const Meteorito& m = meteoritos[i];
		float dx = e.x - m.pos[0];
		float dy = e.y - m.pos[1];
		float dz = e.z - m.pos[2];
		float rr = radioColision(m) + RADIO_NAVE;
		float d2 = dx * dx + dy * dy + dz * dz;
		if (d2 >= rr * rr) continue;

		float d = sqrt(d2);
		if (d < 1e-4f) { dx = 0; dy = 0; dz = 1; d = 1; }

		// La nave rebota: se coloca fuera del meteorito y se detiene
		e.x = m.pos[0] + dx / d * rr;
		e.y = m.pos[1] + dy / d * rr;
		e.z = m.pos[2] + dz / d * rr;
		limitarNave(e);
		camara.seto(e);
		velocidad = 0;

		if (invulnerable <= 0) {
			escudo -= 20.0f;
			invulnerable = 1.0f;
			flashDanio = 0.5f;
			if (escudo <= 0) {
				float p[3] = { e.x, e.y, e.z };
				crearExplosion(p, 1.5f);
				cout << "NAVE DESTRUIDA. Puntos: " << puntos << endl;
				teletransportar();
				escudo = 100.0f;
				puntos = 0;
			}
		}
		break;
	}
}

/***************** Texturas *****************/

void loadImageFile(const char* nombre)
{
	FREE_IMAGE_FORMAT formato = FreeImage_GetFileType(nombre, 0);
	FIBITMAP* imagen = FreeImage_Load(formato, nombre);
	if (imagen == NULL) {
		cerr << endl << "NO SE ENCONTRO LA IMAGEN " << nombre << endl;
		return;
	}
	FIBITMAP* imagen32b = FreeImage_ConvertTo32Bits(imagen);

	// Lectura de dimensiones y colores
	int w = FreeImage_GetWidth(imagen32b);
	int h = FreeImage_GetHeight(imagen32b);
	GLubyte* texeles = FreeImage_GetBits(imagen32b);

	// Carga como textura actual
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_BGRA_EXT,
		GL_UNSIGNED_BYTE, texeles);

	// Liberar recursos
	FreeImage_Unload(imagen);
	FreeImage_Unload(imagen32b);
}

void cargarTextura(GLuint id, const char* nombre)
{
	glBindTexture(GL_TEXTURE_2D, id);
	loadImageFile(nombre);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

void loadTexture()
{
	// Generar los objetos textura
	glGenTextures(NUM_TEX, tex);

	cargarTextura(tex[TEX_PLATAFORMA], "plataforma.jpg");
	cargarTextura(tex[TEX_METEORITO], "meteorito.jpg");
	cargarTextura(tex[TEX_ESPACIO], "espacio.jpg");
	cargarTextura(tex[TEX_CABINA], "cabina.png");

	// La cabina no se repite: sin bordes artificiales
	glBindTexture(GL_TEXTURE_2D, tex[TEX_CABINA]);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	// Habilitar las texturas
	glEnable(GL_TEXTURE_2D);

	// Generacion automatica lineal
	GLfloat planoS[] = { 0.5f, 0, 0, 0 };
	GLfloat planoT[] = { 0, 0.5f, 0, 0 };
	glTexGeni(GL_S, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
	glTexGenfv(GL_S, GL_OBJECT_PLANE, planoS);
	glTexGeni(GL_T, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
	glTexGenfv(GL_T, GL_OBJECT_PLANE, planoT);

	// Brillos separados de la textura
	glLightModeli(GL_LIGHT_MODEL_COLOR_CONTROL, GL_SEPARATE_SPECULAR_COLOR);
}

/***************** Interfaz *****************/

void cabecear(float grados)
{
	camara.rotar(rad(grados), camara.getu());
}

void guinar(float grados)
{
	camara.rotar(rad(grados), camara.getv());
}

void alabear(float grados)
{
	camara.rotar(rad(grados), camara.getw());
}

void acelerar()
{
	velocidad += INCREMENTO_V;
	if (velocidad > V_MAX) velocidad = V_MAX;
}

void frenar()
{
	velocidad -= INCREMENTO_V;
	if (velocidad < 0) velocidad = 0;
}

void onMover(int x, int y)
{
	int cx = glutGet(GLUT_WINDOW_WIDTH) / 2;
	int cy = glutGet(GLUT_WINDOW_HEIGHT) / 2;

	if (x == cx && y == cy) return;

	if (primeraVez) {
		primeraVez = false;
		glutWarpPointer(cx, cy);
		return;
	}

	guinar(-(x - cx) * GRADOS2PIXEL);
	cabecear(-(y - cy) * GRADOS2PIXEL);

	glutWarpPointer(cx, cy);
}

void onClick(int boton, int estado, int x, int y)
{
	if (boton == GLUT_LEFT_BUTTON && estado == GLUT_DOWN) disparar();
}

void onIdle()
{
	int ahora = glutGet(GLUT_ELAPSED_TIME);          // ms
	float dt = (ahora - tAnterior) / 1000.0f;		// s
	tAnterior = ahora;
	if (dt > 0.05f) dt = 0.05f;                      // evita saltos si hay un parón

	// Alabeo continuo mientras se mantiene la tecla
	if (alabeoIzq) alabear(VEL_ALABEO * dt);
	if (alabeoDer) alabear(-VEL_ALABEO * dt);

	// distancia = velocidad * tiempo
	Vec3 e = camara.geto() - camara.getw() * (velocidad * dt);
	limitarNave(e);                                   // la nave no sale del espacio
	camara.seto(e);

	// Salto hiperespacial
	if (saltoT >= 0) {
		saltoT += dt;
		if (!saltoHecho && saltoT >= DUR_SALTO / 2) {
			teletransportar();
			saltoHecho = true;
		}
		if (saltoT >= DUR_SALTO) saltoT = -1;
	}

	if (enfriamiento > 0) enfriamiento -= dt;

	actualizarMeteoritos(dt);
	colisionesMeteoritos();
	colisionNave(dt);
	actualizarBalas(dt);
	actualizarExplosiones(dt);

	glutPostRedisplay();
}

/***************** Escena *****************/

void dibujarMalla()
{
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

	// Material de la plataforma
	glCallList(plata);

	// Textura de la plataforma
	glBindTexture(GL_TEXTURE_2D, tex[TEX_PLATAFORMA]);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glCallList(malla);
}

// Cuatro balizas parpadeantes en las esquinas de la plataforma
void dibujarBalizas()
{
	const float p = DIM_ESPACIO / 2.0f - 1.5f;
	float t = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;

	GLfloat gris[] = { 0.5f, 0.5f, 0.55f, 1.0f };
	GLfloat espec[] = { 0.3f, 0.3f, 0.3f, 1.0f };

	glDisable(GL_TEXTURE_2D);
	glMaterialfv(GL_FRONT, GL_DIFFUSE, gris);
	glMaterialfv(GL_FRONT, GL_SPECULAR, espec);
	glMaterialf(GL_FRONT, GL_SHININESS, 30);

	for (int i = 0; i < 4; i++) {
		float sx = (i & 1) ? p : -p;
		float sy = (i & 2) ? p : -p;

		// Poste
		glPushMatrix();
		glTranslatef(sx, sy, 0.75f);
		glScalef(0.2f, 0.2f, 1.5f);
		glutSolidCube(1.0);
		glPopMatrix();

		// Luz parpadeante (sin iluminacion, color animado)
		float b = 0.5f + 0.5f * sin(t * 4.0f + (i % 2) * PI_F);
		glDisable(GL_LIGHTING);
		glColor3f(b, 0.05f, 0.05f);
		glPushMatrix();
		glTranslatef(sx, sy, 1.7f);
		glutSolidSphere(0.25, 12, 12);
		glPopMatrix();
		glEnable(GL_LIGHTING);
	}

	glEnable(GL_TEXTURE_2D);
	glColor4f(1, 1, 1, 1);
}

void dibujarFondo()
{
	const float h = DIM_ESPACIO / 2.0f;
	const float D = (float)DIM_ESPACIO;

	glDisable(GL_LIGHTING);
	glBindTexture(GL_TEXTURE_2D, tex[TEX_ESPACIO]);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);

	glBegin(GL_QUADS);
	// Cara y = -h
	glTexCoord2f(0, 0); glVertex3f(-h, -h, 0);
	glTexCoord2f(1, 0); glVertex3f(h, -h, 0);
	glTexCoord2f(1, 1); glVertex3f(h, -h, D);
	glTexCoord2f(0, 1); glVertex3f(-h, -h, D);
	// Cara y = +h
	glTexCoord2f(0, 0); glVertex3f(h, h, 0);
	glTexCoord2f(1, 0); glVertex3f(-h, h, 0);
	glTexCoord2f(1, 1); glVertex3f(-h, h, D);
	glTexCoord2f(0, 1); glVertex3f(h, h, D);
	// Cara x = -h
	glTexCoord2f(0, 0); glVertex3f(-h, h, 0);
	glTexCoord2f(1, 0); glVertex3f(-h, -h, 0);
	glTexCoord2f(1, 1); glVertex3f(-h, -h, D);
	glTexCoord2f(0, 1); glVertex3f(-h, h, D);
	// Cara x = +h
	glTexCoord2f(0, 0); glVertex3f(h, -h, 0);
	glTexCoord2f(1, 0); glVertex3f(h, h, 0);
	glTexCoord2f(1, 1); glVertex3f(h, h, D);
	glTexCoord2f(0, 1); glVertex3f(h, -h, D);
	// Cara z = D (techo)
	glTexCoord2f(0, 0); glVertex3f(-h, -h, D);
	glTexCoord2f(1, 0); glVertex3f(h, -h, D);
	glTexCoord2f(1, 1); glVertex3f(h, h, D);
	glTexCoord2f(0, 1); glVertex3f(-h, h, D);
	glEnd();

	glEnable(GL_LIGHTING);
}

/***************** 2D: cabina, mirilla, efectos *****************/

static void inicio2D()
{
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, 1, 0, 1);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_LIGHTING);
	glDisable(GL_DEPTH_TEST);
	glDepthMask(GL_FALSE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

static void fin2D()
{
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_LIGHTING);
	glColor4f(1, 1, 1, 1);

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
}

static void dibujarTexto(float x, float y, const char* s)
{
	glRasterPos2f(x, y);
	for (; *s; s++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, *s);
}

void dibujarCabina()
{
	inicio2D();

	// Imagen de la cabina 
	glBindTexture(GL_TEXTURE_2D, tex[TEX_CABINA]);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
	glColor4f(1, 1, 1, 1);
	glBegin(GL_QUADS);
	glTexCoord2f(0, 0); glVertex2f(0, 0);
	glTexCoord2f(1, 0); glVertex2f(1, 0);
	glTexCoord2f(1, 1); glVertex2f(1, 1);
	glTexCoord2f(0, 1); glVertex2f(0, 1);
	glEnd();

	glDisable(GL_TEXTURE_2D);

	// Indicador de velocidad 
	const float x0 = 0.6125f, x1 = 0.8500f, y0 = 0.0600f, y1 = 0.1000f;
	float f = velocidad / V_MAX;
	glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
	glRectf(x0, y0, x1, y1);
	glColor4f(f, 1.0f - 0.7f * f, 0.2f, 0.85f);
	glRectf(x0 + 0.004f, y0 + 0.006f, x0 + 0.004f + f * (x1 - x0 - 0.008f), y1 - 0.006f);

	// Indicador de escudo (simetrico al de velocidad; ajustar a la imagen de la cabina)
	const float s0 = 0.1500f, s1 = 0.3875f;
	float g = max(0.0f, escudo) / 100.0f;
	glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
	glRectf(s0, y0, s1, y1);
	glColor4f(1.0f - g, g, 0.2f, 0.85f);
	glRectf(s0 + 0.004f, y0 + 0.006f, s0 + 0.004f + g * (s1 - s0 - 0.008f), y1 - 0.006f);

	// Puntuacion
	char buf[32];
	sprintf_s(buf, "PUNTOS: %d", puntos);
	glColor3f(1, 1, 1);
	dibujarTexto(s0, y1 + 0.015f, buf);

	glEnable(GL_TEXTURE_2D);
	fin2D();
}

void dibujarEfectos()
{
	int W = glutGet(GLUT_WINDOW_WIDTH);
	int H = glutGet(GLUT_WINDOW_HEIGHT);
	if (H == 0) return;

	inicio2D();
	glDisable(GL_TEXTURE_2D);

	// Mirilla (solo en primera persona)
	if (!vistaGeneral && !terceraPersona) {
		float dx = 0.012f;
		float dy = dx * W / H;      // misma longitud en pixeles
		glColor4f(0.3f, 1.0f, 0.3f, 0.8f);
		glBegin(GL_LINES);
		glVertex2f(0.5f - dx, 0.5f); glVertex2f(0.5f - dx / 3, 0.5f);
		glVertex2f(0.5f + dx / 3, 0.5f); glVertex2f(0.5f + dx, 0.5f);
		glVertex2f(0.5f, 0.5f - dy); glVertex2f(0.5f, 0.5f - dy / 3);
		glVertex2f(0.5f, 0.5f + dy / 3); glVertex2f(0.5f, 0.5f + dy);
		glEnd();
	}

	// Destello rojo al chocar
	if (flashDanio > 0) {
		glColor4f(1.0f, 0.0f, 0.0f, 0.5f * (flashDanio / 0.5f));
		glRectf(0, 0, 1, 1);
	}

	// Destello blanco del salto hiperespacial
	if (saltoT >= 0) {
		glColor4f(1.0f, 1.0f, 1.0f, sin(PI_F * saltoT / DUR_SALTO));
		glRectf(0, 0, 1, 1);
	}

	glEnable(GL_TEXTURE_2D);
	fin2D();
}

/***************** Camara, luces y vistas *****************/

float fovActual()
{
	// Durante el salto el campo de vision se abre y se cierra (efecto tunel)
	if (saltoT >= 0) return FOV + 50.0f * sin(PI_F * saltoT / DUR_SALTO);
	return FOV;
}

void ponerProyeccion()
{
	int W = glutGet(GLUT_WINDOW_WIDTH);
	int H = glutGet(GLUT_WINDOW_HEIGHT);
	if (H == 0) H = 1;
	float ra = float(W) / H;

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	gluPerspective(fovActual(), ra, 0.1f, DIM_ESPACIO * 2.0f);
	glMatrixMode(GL_MODELVIEW);
}

void ponerCamara()
{
	if (vistaGeneral) {
		gluLookAt(0, -DIM_ESPACIO * 0.8, DIM_ESPACIO * 0.8,
			0, 0, 0,
			0, 0, 1);
		return;
	}

	Vec3 e = camara.geto();
	Vec3 v = camara.getv();
	Vec3 w = camara.getw();

	if (terceraPersona) {
		// Camara detras y por encima de la nave, mirando hacia ella
		const float h = DIM_ESPACIO / 2.0f - 0.1f;
		float cx = e.x + w.x * 4.0f + v.x * 1.2f;
		float cy = e.y + w.y * 4.0f + v.y * 1.2f;
		float cz = e.z + w.z * 4.0f + v.z * 1.2f;
		cx = max(-h, min(h, cx));
		cy = max(-h, min(h, cy));
		cz = max(0.2f, min(DIM_ESPACIO - 0.2f, cz));
		gluLookAt(cx, cy, cz,
			e.x - w.x * 3.0f, e.y - w.y * 3.0f, e.z - w.z * 3.0f,
			v.x, v.y, v.z);
	}
	else {
		Vec3 mira = e - w;
		gluLookAt(e.x, e.y, e.z,
			mira.x, mira.y, mira.z,
			v.x, v.y, v.z);
	}
}

// Debe llamarse justo despues de colocar la camara
void ponerLuces()
{
	// LIGHT0: sol (direccional)
	float L0P[4] = { 0, 0, 1, 0 };
	glLightfv(GL_LIGHT0, GL_POSITION, L0P);

	// LIGHT3: luz puntual sobre la plataforma
	float L3P[4] = { 0, 0, 6, 1 };
	glLightfv(GL_LIGHT3, GL_POSITION, L3P);

	// LIGHT1 y LIGHT2: focos en las alas, solidarios a la nave
	// (se colocan en el sistema de la nave, valen para cualquier camara)
	float LIP[4] = { -0.5f, 0, 0, 1 };
	float LDP[4] = { 0.5f, 0, 0, 1 };
	float dirIzq[3] = { -0.1f, -0.25f, -1 };
	float dirDer[3] = { 0.1f, -0.25f, -1 };

	glPushMatrix();
	multMatrizNave();
	glLightfv(GL_LIGHT1, GL_POSITION, LIP);
	glLightfv(GL_LIGHT1, GL_SPOT_DIRECTION, dirIzq);
	glLightfv(GL_LIGHT2, GL_POSITION, LDP);
	glLightfv(GL_LIGHT2, GL_SPOT_DIRECTION, dirDer);
	glPopMatrix();
}

// Minimapa cenital en la esquina superior derecha
void dibujarMinimapa()
{
	int W = glutGet(GLUT_WINDOW_WIDTH);
	int H = glutGet(GLUT_WINDOW_HEIGHT);
	int s = min(W, H) / 3;
	int x0 = W - s - 10;
	int y0 = H - s - 10;
	const float h = DIM_ESPACIO / 2.0f;

	glEnable(GL_SCISSOR_TEST);
	glScissor(x0, y0, s, s);
	glViewport(x0, y0, s, s);
	glClearColor(0.0f, 0.06f, 0.12f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(-h, h, -h, h, 1, 200);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
	gluLookAt(0, 0, 100, 0, 0, 0, 0, 1, 0);
	ponerLuces();

	dibujarMalla();
	dibujarMeteoritos();
	dibujarMarcaNave();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	// Marco del minimapa
	inicio2D();
	glDisable(GL_TEXTURE_2D);
	glColor3f(1, 1, 1);
	glLineWidth(2);
	glBegin(GL_LINE_LOOP);
	glVertex2f(0.003f, 0.003f); glVertex2f(0.997f, 0.003f);
	glVertex2f(0.997f, 0.997f); glVertex2f(0.003f, 0.997f);
	glEnd();
	glLineWidth(1);
	glEnable(GL_TEXTURE_2D);
	fin2D();

	glDisable(GL_SCISSOR_TEST);
	glViewport(0, 0, W, H);
}

void init()
{
	cout << "GL version " << glGetString(GL_VERSION) << endl;

	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_LIGHTING);
	glEnable(GL_NORMALIZE);

	// Luces

	// LIGHT0: el sol
	glEnable(GL_LIGHT0);
	glLightfv(GL_LIGHT0, GL_DIFFUSE, GRISCLARO);
	glLightfv(GL_LIGHT0, GL_SPECULAR, BLANCO);

	// LIGHT1 y LIGHT2: focales en las alas 
	glEnable(GL_LIGHT1);
	glLightfv(GL_LIGHT1, GL_DIFFUSE, BLANCO);
	glLightfv(GL_LIGHT1, GL_SPECULAR, BLANCO);
	glLightf(GL_LIGHT1, GL_SPOT_CUTOFF, 10);
	glLightf(GL_LIGHT1, GL_SPOT_EXPONENT, 20);

	glEnable(GL_LIGHT2);
	glLightfv(GL_LIGHT2, GL_DIFFUSE, BLANCO);
	glLightfv(GL_LIGHT2, GL_SPECULAR, BLANCO);
	glLightf(GL_LIGHT2, GL_SPOT_CUTOFF, 10);
	glLightf(GL_LIGHT2, GL_SPOT_EXPONENT, 20);

	// LIGHT3: luz calida puntual sobre la plataforma con atenuacion
	GLfloat calida[] = { 1.0f, 0.65f, 0.3f, 1.0f };
	glEnable(GL_LIGHT3);
	glLightfv(GL_LIGHT3, GL_DIFFUSE, calida);
	glLightfv(GL_LIGHT3, GL_SPECULAR, calida);
	glLightf(GL_LIGHT3, GL_CONSTANT_ATTENUATION, 1.0f);
	glLightf(GL_LIGHT3, GL_LINEAR_ATTENUATION, 0.08f);
	glLightf(GL_LIGHT3, GL_QUADRATIC_ATTENUATION, 0.0f);

	// Material de la plataforma
	plata = glGenLists(1);

	glNewList(plata, GL_COMPILE);
	glMaterialfv(GL_FRONT, GL_DIFFUSE, GRISCLARO);
	glMaterialfv(GL_FRONT, GL_SPECULAR, BLANCO);
	glMaterialf(GL_FRONT, GL_SHININESS, 90);
	glEndList();

	malla = glGenLists(1);

	const float paso = float(DIM_ESPACIO) / CELDAS_LADO;
	const float ini = -DIM_ESPACIO / 2.0f;
	const float k = REP_PLATAFORMA / DIM_ESPACIO;   // coordenada de textura por unidad

	glNewList(malla, GL_COMPILE);
	glNormal3f(0, 0, 1);
	for (int i = 0; i < CELDAS_LADO; i++) {
		float y0 = ini + i * paso;
		float y1 = y0 + paso;

		glBegin(GL_QUAD_STRIP);
		for (int j = 0; j <= CELDAS_LADO; j++) {
			float x = ini + j * paso;
			glTexCoord2f((x - ini) * k, (y1 - ini) * k);
			glVertex3f(x, y1, 0);
			glTexCoord2f((x - ini) * k, (y0 - ini) * k);
			glVertex3f(x, y0, 0);
		}
		glEnd();
	}
	glEndList();

	// Texturas y meteoritos
	loadTexture();
	srand((unsigned)time(NULL));
	crearMeteoritos();
}

void display()
{
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	ponerProyeccion();
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();

	ponerCamara();
	ponerLuces();

	if (vistaGeneral) ejes();
	else dibujarFondo();

	// Escena
	dibujarMeteoritos();
	dibujarMalla();
	dibujarBalizas();
	dibujarBalas();
	if (vistaGeneral || terceraPersona) dibujarNave();
	dibujarExplosiones();            // transparentes: al final de la escena 3D

	// Cabina (solo 1a persona)
	if (cabinaOn && !vistaGeneral && !terceraPersona) dibujarCabina();

	dibujarEfectos();
	if (minimapaOn) dibujarMinimapa();

	glutSwapBuffers();
}

void reshape(GLint ancho, GLint alto)
{
	// La proyeccion se recalcula en display() con la relacion de aspecto actual
	glViewport(0, 0, ancho, alto);
}

void onKey(unsigned char tecla, int x, int y)
{
	switch (tecla) {
	case 'a': acelerar(); break;
	case 'z': frenar(); break;
	case 'q': alabeoIzq = true; break;
	case 'e': alabeoDer = true; break;
	case ' ': disparar(); break;
	case 'h':
		if (saltoT < 0) { saltoT = 0; saltoHecho = false; }
		break;
	case 'v': vistaGeneral = !vistaGeneral; break;
	case 't': terceraPersona = !terceraPersona; break;
	case 'm': minimapaOn = !minimapaOn; break;
	case 'c': cabinaOn = !cabinaOn; break;
	case 'l':
		if (focosOn) {
			glDisable(GL_LIGHT1);
			glDisable(GL_LIGHT2);
		}
		else {
			glEnable(GL_LIGHT1);
			glEnable(GL_LIGHT2);
		}
		focosOn = !focosOn;
		break;
	case 27:  exit(0); break;
	}
}

void onKeyUp(unsigned char tecla, int x, int y)
{
	switch (tecla) {
	case 'q': alabeoIzq = false; break;
	case 'e': alabeoDer = false; break;
	}
}

int main(int argc, char** argv)
{
	FreeImage_Initialise();

	cout << "CONTROLES" << endl
		<< "  raton               : cabeceo y guinada" << endl
		<< "  boton izq / ESPACIO : disparar" << endl
		<< "  a / z               : acelerar / frenar" << endl
		<< "  q / e               : alabeo izquierda / derecha" << endl
		<< "  h                   : salto hiperespacial" << endl
		<< "  l                   : focos de la nave on/off" << endl
		<< "  c                   : cabina visible/invisible" << endl
		<< "  t                   : camara 1a / 3a persona" << endl
		<< "  m                   : minimapa on/off" << endl
		<< "  v                   : vista general on/off" << endl
		<< "  ESC                 : salir" << endl;

	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
	glutInitWindowSize(800, 600);
	glutInitWindowPosition(50, 50);

	glutCreateWindow(PROYECTO);
	glutSetCursor(GLUT_CURSOR_NONE);
	init();

	glutKeyboardFunc(onKey);
	glutKeyboardUpFunc(onKeyUp);
	glutMouseFunc(onClick);
	glutDisplayFunc(display);
	glutReshapeFunc(reshape);
	glutPassiveMotionFunc(onMover);
	glutMotionFunc(onMover);          // para seguir girando con el boton pulsado
	glutIdleFunc(onIdle);

	tAnterior = glutGet(GLUT_ELAPSED_TIME);

	glutMainLoop();

	FreeImage_DeInitialise();
}