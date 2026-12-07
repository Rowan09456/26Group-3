# from flask import Flask
# from flask_restful import Api, Resource
# from datetime import datetime

# app = Flask(__name__)

# api = Api(app)

# class LogReadings(Resource):
#     def get(self, StationID, Sensor1, Sensor2, Sensor3,Verbose):
#         now = datetime.now()
#         with open('IoT_Data.txt', 'a') as f:
#             str1 = "%s\t %s\t %6.3f\t %6.3f\t %6.3f\n" %(StationID, now.strftime("%m/%d/%Y, %H:%M:%S"), Sensor1, Sensor2, Sensor3)
#             f.write(str1)
#         f.close()
#         if(Verbose ==1):
#             return{"StationID" : StationID, "Sensor1": Sensor1, "Sensor2": Sensor2, "Sensor3": Sensor3, "Date_Time": now.strftime("%m/%d/%Y, %H:%M:%S") }
#         else:
#             return{ "Logged @" : now.strftime("%m/%d/%Y, %H:%M:%S")}
        

# api.add_resource(LogReadings, "/log/<string:StationID>/<float:Sensor1>/<float:Sensor2>/<float:Sensor3>/<int:Verbose>")

# if __name__ == "__main__":

#     app.run(host="127.0.0.1", port="5000", debug=True)

from flask import Flask, jsonify, request, render_template_string
from pathlib import Path
from threading import Lock
from collections import deque
from datetime import datetime
import json
import random

app = Flask(__name__)
app.config["MAX_CONTENT_LENGTH"] = 4096

LOG_FILE = Path(__file__).with_name("IoT_Data.txt")

log_lock = Lock()
current_password = None
latest = {}

ALLOWED_EVENTS = {
    "status",
    "password_correct",
    "password_incorrect",
    "person_present",
    "person_left",
    "ambient_ok",
    "ambient_nok",
    "door_open",
    "door_closed",
    "password_reset_required",
    "password_changed",
}


@app.after_request
def no_cache(response):
    response.headers["Cache-Control"] = "no-store"
    return response


@app.post("/log")
def log_event():
    global latest

    data = request.get_json(silent=True)

    if not isinstance(data, dict):
        return jsonify(error="Send a JSON object"), 400

    kind = data.get("event", "status")

    if not isinstance(kind, str) or kind not in ALLOWED_EVENTS:
        return jsonify(error="Invalid event"), 400

    stamp = data.get("rtc_time")

    if not isinstance(stamp, str):
        return jsonify(error="rtc_time is required"), 400

    try:
        datetime.strptime(stamp, "%Y-%m-%dT%H:%M:%S")
    except ValueError:
        return jsonify(error="Invalid RTC timestamp"), 400

    fields = (
        "door_open",
        "ambient_ok",
        "password_ok",
        "person_present",
    )

    for field in fields:
        if not isinstance(data.get(field), bool):
            return jsonify(
                error=field + " must be true or false"
            ), 400

    entry = {
        "station": str(data.get("station", "group3")),
        "event": kind,
        "rtc_time": stamp,
        "received_at": datetime.now().isoformat(timespec="seconds"),
        "door_open": data["door_open"],
        "ambient_ok": data["ambient_ok"],
        "password_ok": data["password_ok"],
        "person_present": data["person_present"],
    }

    with log_lock:
        with LOG_FILE.open("a", encoding="utf-8") as file:
            file.write(json.dumps(entry) + "\n")

        latest = entry

    return jsonify(entry), 201


@app.post("/password")
def update_password():
    global current_password

    data = request.get_json(silent=True)

    password = (
        data.get("password")
        if isinstance(data, dict)
        else None
    )

    if (
        not isinstance(password, str)
        or len(password) != 6
        or any(c not in "ABCD0123456789*#" for c in password)
    ):
        return jsonify(
            error="Invalid six-character password"
        ), 400

    with log_lock:
        current_password = password

    return jsonify(updated=True)


def status_label(value, yes, no):
    if value is None:
        return "UNKNOWN"

    return yes if value else no


@app.route("/")
def home():
    with log_lock:
        state = dict(latest)
        password = current_password
        entries = []

        if LOG_FILE.exists():
            with LOG_FILE.open(encoding="utf-8") as file:
                for line in deque(file, maxlen=100):
                    try:
                        entry = json.loads(line)

                        if isinstance(entry, dict):
                            entries.append(entry)
                    except json.JSONDecodeError:
                        # Ignore lines from the previous logger.
                        pass

    return render_template_string("""
        <!doctype html>
        <html>
        <head>
            <meta charset="utf-8">
            <meta http-equiv="refresh" content="2">
            <title>Group 3 Security System</title>

            <style>
                body {
                    font-family: Arial, sans-serif;
                    margin: 24px;
                }

                table {
                    border-collapse: collapse;
                }

                th, td {
                    border: 1px solid #ccc;
                    padding: 8px;
                    text-align: left;
                }
            </style>
        </head>

        <body>
            <h1>Group 3 Security System</h1>

            <h2>
                Current password:
                {{ password or "Not received" }}
            </h2>

            <p>
                Door:
                {{ label(state.get("door_open"),
                         "OPEN", "CLOSED") }}
            </p>

            <p>
                Ambient:
                {{ label(state.get("ambient_ok"),
                         "OK", "NOK") }}
            </p>

            <p>
                Password status:
                {{ label(state.get("password_ok"),
                         "OK", "NOK") }}
            </p>

            <p>
                Person:
                {{ label(state.get("person_present"),
                         "PRESENT", "ABSENT") }}
            </p>

            <p>
                Last report (RTC):
                {{ state.get("rtc_time", "No reports") }}
            </p>

            <h2>Event Log</h2>

            <table>
                <tr>
                    <th>RTC time</th>
                    <th>Event</th>
                    <th>Door</th>
                    <th>Ambient</th>
                    <th>Password</th>
                    <th>Person</th>
                </tr>

                {% for e in entries|reverse %}
                <tr>
                    <td>{{ e.get("rtc_time", "") }}</td>
                    <td>{{ e.get("event", "") }}</td>

                    <td>
                        {{ label(e.get("door_open"),
                                 "OPEN", "CLOSED") }}
                    </td>

                    <td>
                        {{ label(e.get("ambient_ok"),
                                 "OK", "NOK") }}
                    </td>

                    <td>
                        {{ label(e.get("password_ok"),
                                 "OK", "NOK") }}
                    </td>

                    <td>
                        {{ label(e.get("person_present"),
                                 "PRESENT", "ABSENT") }}
                    </td>
                </tr>
                {% endfor %}
            </table>
        </body>
        </html>
    """,
        state=state,
        password=password,
        entries=entries,
        label=status_label,
    )


# Retains your original GET endpoint.
@app.route("/passwd")
def passwd():
    my_chars = "0123456789ABCD"
    result = "".join(random.sample(my_chars, 6))

    return {"Password": result}


if __name__ == "__main__":
    app.run(
        host="0.0.0.0",
        port=5000,
        ssl_context="adhoc"
    )