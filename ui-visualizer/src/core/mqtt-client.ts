import mqtt from "mqtt";
import { env } from "$env/dynamic/public";

export const MQTT_CLIENT = mqtt.connect(env.PUBLIC_WS_URL || "ws://localhost:8888");
