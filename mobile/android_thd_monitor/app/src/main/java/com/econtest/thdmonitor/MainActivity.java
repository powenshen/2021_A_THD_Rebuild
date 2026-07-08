package com.econtest.thdmonitor;

import android.Manifest;
import android.annotation.SuppressLint;
import android.app.Activity;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothSocket;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.view.View;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.Spinner;
import android.widget.TextView;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.Set;
import java.util.UUID;

public class MainActivity extends Activity {
    private static final UUID SPP_UUID =
            UUID.fromString("00001101-0000-1000-8000-00805F9B34FB");
    private static final int REQ_BT_CONNECT = 21;

    private final List<BluetoothDevice> devices = new ArrayList<>();
    private Spinner deviceSpinner;
    private TextView statusView;
    private TextView resultView;
    private BluetoothSocket socket;
    private OutputStream outputStream;
    private volatile boolean readerRunning;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        buildUi();
        ensurePermission();
        refreshDevices();
    }

    @Override
    protected void onDestroy() {
        readerRunning = false;
        closeSocket();
        super.onDestroy();
    }

    private void buildUi() {
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(32, 32, 32, 32);

        deviceSpinner = new Spinner(this);
        Button refreshButton = new Button(this);
        Button connectButton = new Button(this);
        Button measureButton = new Button(this);
        statusView = new TextView(this);
        resultView = new TextView(this);

        refreshButton.setText("Refresh Paired Devices");
        connectButton.setText("Connect");
        measureButton.setText("Measure");
        statusView.setText("Not connected");
        resultView.setText("Waiting for $A21 frame");
        resultView.setTextSize(18.0f);

        refreshButton.setOnClickListener(v -> refreshDevices());
        connectButton.setOnClickListener(v -> connectSelectedDevice());
        measureButton.setOnClickListener(v -> sendMeasureCommand());

        root.addView(deviceSpinner);
        root.addView(refreshButton);
        root.addView(connectButton);
        root.addView(measureButton);
        root.addView(statusView);
        root.addView(resultView);
        setContentView(root);
    }

    private boolean hasBtConnectPermission() {
        return Build.VERSION.SDK_INT < 31 ||
                checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) == PackageManager.PERMISSION_GRANTED;
    }

    private void ensurePermission() {
        if (!hasBtConnectPermission() && Build.VERSION.SDK_INT >= 31) {
            requestPermissions(new String[]{Manifest.permission.BLUETOOTH_CONNECT}, REQ_BT_CONNECT);
        }
    }

    @SuppressLint("MissingPermission")
    private void refreshDevices() {
        if (!hasBtConnectPermission()) {
            statusView.setText("Bluetooth permission is required");
            return;
        }

        devices.clear();
        List<String> names = new ArrayList<>();
        BluetoothAdapter adapter = BluetoothAdapter.getDefaultAdapter();
        if (adapter == null) {
            statusView.setText("Bluetooth is not available");
            return;
        }

        Set<BluetoothDevice> bondedDevices = adapter.getBondedDevices();
        for (BluetoothDevice device : bondedDevices) {
            devices.add(device);
            names.add(device.getName() + "  " + device.getAddress());
        }

        deviceSpinner.setAdapter(new ArrayAdapter<>(this,
                android.R.layout.simple_spinner_dropdown_item, names));
        statusView.setText(names.isEmpty() ? "Pair HC-05 in Android settings first" : "Select HC-05");
    }

    @SuppressLint("MissingPermission")
    private void connectSelectedDevice() {
        if (!hasBtConnectPermission() || devices.isEmpty()) {
            statusView.setText("No paired Bluetooth device selected");
            return;
        }

        int index = deviceSpinner.getSelectedItemPosition();
        if (index < 0 || index >= devices.size()) {
            return;
        }

        closeSocket();
        BluetoothDevice device = devices.get(index);
        new Thread(() -> {
            try {
                BluetoothSocket newSocket = device.createRfcommSocketToServiceRecord(SPP_UUID);
                newSocket.connect();
                socket = newSocket;
                outputStream = newSocket.getOutputStream();
                readerRunning = true;
                runOnUiThread(() -> statusView.setText("Connected: " + device.getName()));
                readLoop(newSocket.getInputStream());
            } catch (IOException ex) {
                runOnUiThread(() -> statusView.setText("Connect failed: " + ex.getMessage()));
                closeSocket();
            }
        }).start();
    }

    private void sendMeasureCommand() {
        OutputStream out = outputStream;
        if (out == null) {
            statusView.setText("Connect first");
            return;
        }

        try {
            out.write('X');
            out.flush();
            statusView.setText("Measure command sent");
        } catch (IOException ex) {
            statusView.setText("Send failed: " + ex.getMessage());
            closeSocket();
        }
    }

    private void readLoop(InputStream inputStream) throws IOException {
        byte[] buffer = new byte[128];
        StringBuilder line = new StringBuilder();

        while (readerRunning) {
            int count = inputStream.read(buffer);
            if (count < 0) {
                break;
            }

            String text = new String(buffer, 0, count, StandardCharsets.US_ASCII);
            for (int i = 0; i < text.length(); ++i) {
                char ch = text.charAt(i);
                if (ch == '\n') {
                    handleLine(line.toString().trim());
                    line.setLength(0);
                } else if (ch != '\r') {
                    if (line.length() < 180) {
                        line.append(ch);
                    } else {
                        line.setLength(0);
                    }
                }
            }
        }
    }

    private void handleLine(String line) {
        if (!line.startsWith("$A21,")) {
            return;
        }

        String[] parts = line.split(",");
        if (parts.length != 9) {
            return;
        }

        try {
            double f = Double.parseDouble(parts[1]);
            double fs = Double.parseDouble(parts[2]);
            double amp = Double.parseDouble(parts[3]);
            double h2 = Double.parseDouble(parts[4]);
            double h3 = Double.parseDouble(parts[5]);
            double h4 = Double.parseDouble(parts[6]);
            double h5 = Double.parseDouble(parts[7]);
            double thd = Double.parseDouble(parts[8]);
            String result = String.format(Locale.US,
                    "f: %.2f Hz\nfs: %.2f S/s\namp: %.3f adc\nTHD: %.2f %%\nH2: %.3f\nH3: %.3f\nH4: %.3f\nH5: %.3f",
                    f, fs, amp, thd, h2, h3, h4, h5);
            runOnUiThread(() -> resultView.setText(result));
        } catch (NumberFormatException ignored) {
            runOnUiThread(() -> statusView.setText("Bad frame: " + line));
        }
    }

    private void closeSocket() {
        readerRunning = false;
        outputStream = null;
        BluetoothSocket oldSocket = socket;
        socket = null;
        if (oldSocket != null) {
            try {
                oldSocket.close();
            } catch (IOException ignored) {
            }
        }
    }
}
