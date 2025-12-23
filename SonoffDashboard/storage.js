const fs = require('fs');
const path = require('path');

const DATA_FILE = path.join(__dirname, 'data.json');

// Estructura inicial por defecto
const defaultData = {
    users: [], // { id, username, passwordHash }
    settings: {
        mqtt: {
            host: '172.19.71.3',
            port: 1883,
            username: 'sistemas',
            password: 'kingdom'
        }
    }
};

function readData() {
    if (!fs.existsSync(DATA_FILE)) {
        fs.writeFileSync(DATA_FILE, JSON.stringify(defaultData, null, 2));
        return defaultData;
    }
    try {
        const raw = fs.readFileSync(DATA_FILE);
        return JSON.parse(raw);
    } catch (error) {
        console.error("Error reading data.json:", error);
        return defaultData;
    }
}

function writeData(data) {
    try {
        fs.writeFileSync(DATA_FILE, JSON.stringify(data, null, 2));
        return true;
    } catch (error) {
        console.error("Error writing data.json:", error);
        return false;
    }
}

module.exports = {
    getUsers: () => readData().users,
    addUser: (user) => {
        const data = readData();
        data.users.push(user);
        return writeData(data);
    },
    deleteUser: (id) => {
        const data = readData();
        data.users = data.users.filter(u => u.id !== id);
        return writeData(data);
    },
    findUser: (username) => {
        const data = readData();
        return data.users.find(u => u.username === username);
    },
    getSettings: () => readData().settings,
    saveSettings: (newSettings) => {
        const data = readData();
        data.settings = { ...data.settings, ...newSettings };
        return writeData(data);
    }
};
