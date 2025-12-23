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
