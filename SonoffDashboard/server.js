
const express = require('express');
const app = express();
const http = require('http').createServer(app);
const io = require('socket.io')(http);
const mqtt = require('mqtt');
const path = require('path');
const session = require('express-session');
const bodyParser = require('body-parser');
const bcrypt = require('bcryptjs');
const storage = require('./storage');

app.use(express.static(path.join(__dirname, 'public')));
app.use(bodyParser.json());
app.use(bodyParser.urlencoded({ extended: true }));
app.use(session({
    secret: 'sonoff_secret_key_12345',
    resave: false,
    saveUninitialized: false
}));

// --- Inicialización Admin ---
async function initAdmin() {
    const admin = storage.findUser('admin');
    if (!admin) {
        console.log("Inicializando usuario Admin por defecto...");
        const hashedPassword = await bcrypt.hash('admin123', 10);
        storage.addUser({
            id: Date.now(),
            username: 'admin',
            passwordHash: hashedPassword,
            role: 'admin'
        });
    }
}
initAdmin();

// --- Variables Globales ---
let mqttClient = null;
const devices = {}; // Memoria caché de dispositivos

// --- Función Conexión MQTT ---
function connectMQTT() {
    if (mqttClient) {
        try { mqttClient.end(true); } catch (e) { }
    }

    const settings = storage.getSettings().mqtt;
    const protocol = 'mqtt';
    const brokerUrl = `${protocol}://${settings.host}:${settings.port}`;

    console.log(`Conectando a MQTT: ${brokerUrl}`);

    const options = {
        username: settings.username,
        password: settings.password,
        clientId: 'dashboard_v2_' + Math.random().toString(16).substr(2, 8),
        reconnectPeriod: 5000
    };

    mqttClient = mqtt.connect(brokerUrl, options);

    mqttClient.on('connect', () => {
        console.log('✅ MQTT Conectado');
        mqttClient.subscribe('robot/#');
        io.emit('mqtt_status', { status: 'Connected' });
    });

    mqttClient.on('error', (err) => {
        console.error('❌ MQTT Error:', err.message);
        io.emit('mqtt_status', { status: 'Error', message: err.message });
    });

    mqttClient.on('offline', () => {
        io.emit('mqtt_status', { status: 'Offline' });
    });

    mqttClient.on('message', (topic, message) => {
        processMqttMessage(topic, message.toString());
    });
}

function processMqttMessage(topic, msgString) {
    const parts = topic.split('/');
    if (parts.length < 3) return;

    const deviceName = parts[1];
    const category = parts[2];
    const sub = parts[3];

    if (!devices[deviceName]) {
        devices[deviceName] = {
            id: deviceName,
            ip: '-',
            rssi: 0,
            status: 'Offline',
            power: 'OFF',
            lastSeen: Date.now()
        };
    }
    devices[deviceName].lastSeen = Date.now();

    if (category === 'LWT') {
        devices[deviceName].status = msgString;
    }
    else if (category === 'stat' && sub === 'STATUS') {
        if (msgString === 'ON' || msgString === 'OFF') {
            devices[deviceName].power = msgString;
            devices[deviceName].alarmEndsAt = null; // Clear alarm if manually changed
        } else if (msgString === 'ALARM_ACTIVE') {
            devices[deviceName].power = 'ALARM (ON)';
        } else if (msgString === 'ALARM_FINISHED') {
            devices[deviceName].power = 'OFF';
            devices[deviceName].alarmEndsAt = null;
        }
    }
    else if (category === 'tele' && sub === 'STATE') {
        try {
            const data = JSON.parse(msgString);
            devices[deviceName].ip = data.ip;
            devices[deviceName].rssi = data.rssi;
            devices[deviceName].uptime = data.uptime;
            devices[deviceName].power = data.state;
            if (data.state === 'OFF') devices[deviceName].alarmEndsAt = null;
            devices[deviceName].status = 'Online';
        } catch (e) {
            console.error('JSON Error', e);
        }
    }

    io.emit('device_update', devices[deviceName]);
}

connectMQTT();

// --- Middleware Auth ---
function isAuthenticated(req, res, next) {
    if (req.session.userId) return next();
    res.status(401).json({ error: 'No autorizado' });
}

function isAdmin(req, res, next) {
    if (req.session.role === 'admin') return next();
    res.status(403).json({ error: 'Requiere permisos de administrador' });
}

// --- RUTAS API ---

app.post('/api/login', async (req, res) => {
    const { username, password } = req.body;
    const user = storage.findUser(username);

    if (!user || !(await bcrypt.compare(password, user.passwordHash))) {
        return res.status(401).json({ error: 'Credenciales inválidas' });
    }

    req.session.userId = user.id;
    req.session.username = user.username;
    req.session.role = user.role || 'user'; // Default role user
    res.json({ success: true, user: { username: user.username, role: req.session.role } });
});

app.post('/api/logout', (req, res) => {
    req.session.destroy();
    res.json({ success: true });
});

app.get('/api/check-auth', (req, res) => {
    if (req.session.userId) {
        res.json({
            authenticated: true,
            username: req.session.username,
            role: req.session.role
        });
    } else {
        res.json({ authenticated: false });
    }
});

// Settings (Admin Only)
app.get('/api/settings', isAuthenticated, isAdmin, (req, res) => {
    res.json(storage.getSettings());
});

app.post('/api/settings', isAuthenticated, isAdmin, (req, res) => {
    const { mqtt } = req.body;
    if (mqtt) {
        storage.saveSettings({ mqtt });
        connectMQTT();
    }
    res.json({ success: true });
});

// User Management (Admin Only)
app.get('/api/users', isAuthenticated, isAdmin, (req, res) => {
    const users = storage.getUsers().map(u => ({ id: u.id, username: u.username, role: u.role || 'user' }));
    res.json(users);
});

app.post('/api/users', isAuthenticated, isAdmin, async (req, res) => {
    const { username, password, role } = req.body;
    if (!username || !password) return res.status(400).json({ error: 'Faltan datos' });
    if (storage.findUser(username)) return res.status(400).json({ error: 'Usuario ya existe' });

    const hashedPassword = await bcrypt.hash(password, 10);
    storage.addUser({
        id: Date.now(),
        username,
        passwordHash: hashedPassword,
        role: role || 'user'
    });
    res.json({ success: true });
});

app.delete('/api/users/:id', isAuthenticated, isAdmin, (req, res) => {
    const id = parseInt(req.params.id);
    if (id === req.session.userId) return res.status(400).json({ error: 'No puedes borrarte a ti mismo' });
    storage.deleteUser(id);
    res.json({ success: true });
});

// --- Socket.IO ---
io.on('connection', (socket) => {
    socket.emit('init_devices', devices);

    // Enviar estado actual de MQTT
    if (mqttClient && mqttClient.connected) {
        socket.emit('mqtt_status', { status: 'Connected' });
    } else {
        socket.emit('mqtt_status', { status: 'Offline' });
    }

    socket.on('control_power', (data) => {
        if (!mqttClient) return;
        const topic = `robot/${data.deviceId}/cmnd/POWER`;
        mqttClient.publish(topic, data.state);
    });

    socket.on('control_alarm', (data) => {
        if (!mqttClient) return;
        const topic = `robot/${data.deviceId}/cmnd/ALARM`;
        mqttClient.publish(topic, String(data.duration));

        // Update local state for countdown
        if (devices[data.deviceId]) {
            devices[data.deviceId].alarmEndsAt = Date.now() + (parseInt(data.duration) * 1000);
            devices[data.deviceId].power = 'ALARM (ON)';
            io.emit('device_update', devices[data.deviceId]);
        }
    });
    socket.on('delete_device', (id) => {
        console.log(`Petición eliminar: ${id}`);
        if (devices[id]) {
            delete devices[id];
            io.emit('device_deleted', id);
            console.log(`✅ Eliminado: ${id}`);
        } else {
            console.log(`⚠️ ID no encontrado: ${id}`);
        }
    });
});

// --- Watchdog (Ping Timeout) ---
setInterval(() => {
    const now = Date.now();
    Object.keys(devices).forEach(id => {
        const d = devices[id];
        // Si no hay señales en 7 segundos (Heartbeat es cada 5s), marcar Offline
        if (d.status !== 'Offline' && (now - d.lastSeen > 7000)) {
            console.log(`❌ Dispositivo ${id} marcado Offline por Timeout`);
            d.status = 'Offline';
            io.emit('device_update', d);
        }
    });
}, 2000); // Revisar cada 2 segundos

const PORT = 3000;
http.listen(PORT, () => {
    console.log(`Server V2.2 (Watchdog Active) running on http://localhost:${PORT}`);
});
