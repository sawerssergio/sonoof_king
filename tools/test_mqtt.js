
const mqtt = require('mqtt');

const brokerUrl = 'mqtt://172.19.71.3';
const options = {
    username: 'sistemas',
    password: 'kingdom',
    clientId: 'test_client_' + Math.random().toString(16).substr(2, 8)
};

console.log(`Connecting to ${brokerUrl}...`);
const client = mqtt.connect(brokerUrl, options);

client.on('connect', () => {
    console.log('Connected successfully to MQTT broker!');
    client.end();
    process.exit(0);
});

client.on('error', (err) => {
    console.error('Connection failed:', err.message);
    client.end();
    process.exit(1);
});

setTimeout(() => {
    console.error('Timeout: Could not connect within 10 seconds.');
    client.end();
    process.exit(1);
}, 10000);
