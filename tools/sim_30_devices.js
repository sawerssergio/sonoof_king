const mqtt = require('mqtt');

// Configuración MQTT (Mismo broker que el dashboard)
const BROKER_HOST = '172.19.71.3';
const BROKER_PORT = '1883';
const BROKER_USER = 'sistemas';
const BROKER_PASS = 'kingdom';

const client = mqtt.connect(`mqtt://${BROKER_HOST}:${BROKER_PORT}`, {
    username: BROKER_USER,
    password: BROKER_PASS,
    clientId: 'simulator_30_devs'
});

const DEVICE_COUNT = 30;

client.on('connect', () => {
    console.log(`✅ Simulador Conectado. Generando ${DEVICE_COUNT} dispositivos...`);

    // Crear 30 dispositivos virtuales
    for (let i = 1; i <= DEVICE_COUNT; i++) {
        const id = `SIM_DEV_${String(i).padStart(3, '0')}`;
        simulateDevice(id, i);
    }
});

function simulateDevice(deviceId, index) {
    const topicPrefix = `robot/sonoff_${deviceId}`;
    const topicState = `${topicPrefix}/tele/STATE`;

    // Simular estado inicial
    const ip = `192.168.1.${100 + index}`;

    function sendHeartbeat() {
        const payload = JSON.stringify({
            id: deviceId,
            ip: ip,
            rssi: -50 - Math.floor(Math.random() * 20), // RSSI variable
            uptime: Math.floor(process.uptime()),
            state: Math.random() > 0.5 ? 'ON' : 'OFF' // Random power state
        });

        client.publish(topicState, payload);
    }

    // Enviar heartbeat inmediatamente y luego cada 10s
    sendHeartbeat();
    setInterval(sendHeartbeat, 10000); // Heartbeat cada 10s para mantenerlos "Online"

    // Simular respuesta a comandos (opcional, básico)
    client.subscribe(`${topicPrefix}/cmnd/POWER`);
}

// Log simple para ver que corre
setInterval(() => {
    console.log('...Simulando 30 dispositivos...');
}, 5000);
