<script lang="ts">
  import { LineChart } from "layerchart";
  import { curveLinear } from "d3-shape";
  import * as Chart from "$lib/components/ui/chart/index.js";
  import { onMount } from "svelte";
  import { MQTT_CLIENT } from "../../../core/mqtt-client.ts";

  let maxPoints = 25;
  let chartData = $state<{ timestamp: number; distance: number }[]>([]);

  const TOPIC = "ultrasonic/data";

  onMount(() => {
    MQTT_CLIENT.on("connect", () => {
      console.log("Connected to MQTT broker");
      MQTT_CLIENT.subscribe(TOPIC, (err) => {
        if (err) {
          console.error("Failed to subscribe to topic", err);
        } else {
          console.log("Subscribed to topic", TOPIC);
        }
      });

      MQTT_CLIENT.on("message", (topic, message) => {
        const distance = parseFloat(JSON.parse(message.toString()).distance);
        if (chartData.length === maxPoints) {
          chartData.shift();
        }

        chartData = [...chartData, { timestamp: Date.now(), distance }];
      });
    });
  });

  const chartConfig = {
    distance: { label: "Distance", color: "var(--chart-1)" },
  } satisfies Chart.ChartConfig;
</script>

<div class="w-[90vw] h-[400px] mt-12 relative mx-auto">
  <Chart.Container config={chartConfig}>
    <LineChart
      data={chartData}
      x="timestamp"
      y="distance"
      axis={true}
      series={[
        {
          key: "distance",
          label: "Distance",
          color: chartConfig.distance.color,
        },
      ]}
      props={{
        spline: { curve: curveLinear, strokeWidth: 2 },
        xAxis: {
          format: (v: number) => v.toString(),
        },
        highlight: { points: { r: 4 } },
      }}
    >
      {#snippet tooltip()}
        <Chart.Tooltip hideLabel />
      {/snippet}
    </LineChart>
  </Chart.Container>
</div>
