import { Aedes } from "aedes";
import net from "net";
import { createServer, IncomingMessage } from "node:http";
import { WebSocketServer, createWebSocketStream, WebSocket } from "ws";

async function main() {
  const broker = await Aedes.createBroker();

  // MQTT TCP
  const tcpServer = net.createServer(broker.handle);
  tcpServer.listen(1883, "0.0.0.0", () => {
    console.log("🚀 MQTT TCP broker on port 1883");
  });

  // MQTT WebSocket
  const httpServer = createServer();
  const wss = new WebSocketServer({
    server: httpServer,
  });

  wss.on("connection", (websocket: WebSocket, req: IncomingMessage) => {
    const stream = createWebSocketStream(websocket);
    broker.handle(stream, req);
  });

  httpServer.listen(8888, "0.0.0.0", function () {
    console.log("websocket server listening on port ", 8888);
  });

  // Events
  broker.on("client", (client) => {
    console.log(`🔌 Client connected: ${client.id}`);
  });

  broker.on("clientDisconnect", (client) => {
    console.log(`❌ Client disconnected: ${client.id}`);
  });

  broker.on("publish", (packet, client) => {
    if (client) {
      console.log(
        `📨 ${client.id} → ${packet.topic}: ${packet.payload.toString()}`
      );
    }
  });
}
main();
