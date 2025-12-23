# Sistema de Control Industrial Sonoff - Chicken's Kingdom 🐔

Sistema de gestión para dispositivos Sonoff Basic R2 modificados para control industrial (electroválvulas), con dashboard web de monitoreo y control centralizado.

## 📂 Estructura del Proyecto

*   `src/`: Código fuente del Firmware (C++ / Arduino) para PlatformIO.
*   `SonoffDashboard/`: Servidor Web (Node.js) y Frontend.
*   `tools/`: Scripts de utilidad (prueba MQTT, edición de imagenes).
*   `platformio.ini`: Configuración de compilación del firmware.

---

## 🔌 1. Firmware (Sonoff Basic R2)

El firmware utiliza **PlatformIO**. Gestiona la conexión WiFi, MQTT y actualizaciones OTA.

### 🛠️ Instalación y Carga
1.  Asegúrate de tener instalado **VSCode** con la extensión **PlatformIO**.
2.  Conecta el Sonoff en **Modo Programación**:
    *   Desconecta USB.
    *   Mantén presionado el **Botón Físico**.
    *   Conecta USB. suelta el botón después de 1 segundo.
3.  Ejecuta el comando de subida:
    ```bash
    pio run --target upload
    ```
    *O usa la flecha ➡️ en la barra inferior de PlatformIO.*

### 📶 Configuración de Red (WiFi)
Al encenderse por primera vez o tras un reset, el dispositivo crea un Punto de Acceso:
*   **SSID**: `ChickenKingdom_Config`
*   **Pasos**:
    1.  Conéctate a esa red WiFi con tu celular/PC.
    2.  Se abrirá automáticamente el portal de configuración.
    3.  Selecciona tu red WiFi local ("Escanear") e ingresa la contraseña.
    4.  El dispositivo se reiniciará y conectará.

### 🔄 Reset de Fábrica (Borrar WiFi)
Si cambias de router o contraseña:
1.  Con el dispositivo encendido, **mantén presionado el botón físico por 5 segundos**.
2.  El LED parpadeará y el dispositivo se reiniciará en modo configuración (`ChickenKingdom_Config`).

### 📡 OTA (Actualización Inalámbrica)
Para actualizar sin cables en el futuro:
*   **Puerto**: Detectado automáticamente como `Sonoff-[ID]`.
*   **Contraseña**: `kingdom`.

---

## 💻 2. Dashboard Web de Gestión

Interfaz web moderna para controlar múltiples dispositivos, con gestión de usuarios y roles.

### 🚀 Instalación
1.  Abre una terminal en la carpeta `SonoffDashboard`:
    ```powershell
    cd SonoffDashboard
    ```
2.  Instala las dependencias (solo la primera vez):
    ```powershell
    npm install
    ```

### ▶️ Ejecución
1.  Inicia el servidor:
    ```powershell
    node server.js
    ```
2.  Abre en tu navegador: **[http://localhost:3000](http://localhost:3000)**

### 🔐 Acceso y Usuarios
El sistema tiene seguridad por roles. No hay registro público.
*   **Usuario Administrador por Defecto**:
    *   Usuario: `admin`
    *   Contraseña: `admin123`
*   **Gestión de Usuarios**:
    *   Ingresa como Admin.
    *   Ve al menú **"👥 Usuarios"** en la barra superior.
    *   Desde allí puedes crear cuentas para operarios o eliminar accesos.

### ⚙️ Configuración MQTT
Para cambiar el Broker MQTT al que se conecta el Dashboard:
1.  Ingresa como Admin.
2.  Clic en **"⚙ Config"**.
3.  Edita Host, Puerto y Credenciales. Se guardarán automáticamente y el sistema reconectará.

---

## ⚠️ Notas de Hardware (Electroválvulas 24VDC)

> [!WARNING]
> **PELIGRO DE VOLTAJE**: La salida del Sonoff Basic es de **110/220V AC**.

Para controlar válvulas de **24V DC**:
1.  NO conectar la válvula directa al Sonoff.
2.  Usar la salida del Sonoff para activar la bobina de un **Relé/Contactor de 110/220V**.
3.  Usar los contactos secos de ese relé intermedio para cerrar el circuito de 24V de la válvula.

---

**Desarrollado para Chicken's Kingdom 🍗**
# 🚀 Guía de Instalación en Otra PC

Para llevar este sistema a una computadora nueva, sigue estos pasos. **No basta con copiar y pegar**, ya que necesitamos instalar el "motor" que mueve todo.

## 1. Descargas Necesarias (Solo una vez)
Antes de copiar tus archivos, instala esto en la nueva PC:

1.  **Node.js**: Descarga la versión "LTS" desde [nodejs.org](https://nodejs.org/) e instálala (siguiente, siguiente...).
2.  **Mosquitto MQTT** (Opcional): Si esta nueva PC va a ser el servidor central, instala [Mosquitto](https://mosquitto.org/). Si ya tienes el servidor MQTT en otra máquina y esta PC solo es para ver el dashboard, salta este paso.

## 2. Copiar Archivos
Copia toda la carpeta del proyecto `ALARMA` (o descarga tu repositorio de GitHub) en la ubicación que prefieras (ej: Escritorio o Documentos).

## 3. Instalar Dependencias
El código necesita descargar sus "piezas" automáticamente.
1.  Entra a la carpeta del dashboard: `ALARMA/SonoffDashboard`.
2.  Haz clic derecho en un espacio vacío -> "Abrir en Terminal" (o CMD).
3.  Escribe esto y dale Enter:
    ```cmd
    npm install
    ```
    *(Verás que aparece una carpeta `node_modules`. Eso es bueno).*

## 4. Configurar IP (Importante)
Si la IP de la nueva PC es diferente a la anterior (ej. antes era `172.19.71.3` y ahora es `192.168.1.50`):
1.  Inicia el servidor (paso 5).
2.  Entra al Dashboard Web.
3.  Ve a **Configuración**.
4.  Cambia la **IP del Broker MQTT** por la IP de la nueva PC.
5.  *Nota:* También tendrás que reconfigurar los Sonoff para que apunten a esta nueva IP (usando el Modo Rescate).

## 5. Iniciar el Sistema
Tienes dos formas:

### Opción A: Manual (Doble Clic)
- Ejecuta el archivo `start_dashboard.bat`.
- Se abrirá una ventana negra (no la cierres).
- Ve a `http://localhost:3000`.

### Opción B: Automática (Servicio Profesional)
Si quieres que arranque solo con Windows (igual que en tu PC anterior):
1.  Abre la terminal en la carpeta.
2.  Ejecuta estos 3 comandos uno por uno:
    ```cmd
    npm install -g pm2 pm2-windows-startup
    pm2-startup install
    pm2 start server.js --name "sonoff-dashboard"
    pm2 save
    ```

¡Listo! Tu sistema domótico está migrado. 🐔
