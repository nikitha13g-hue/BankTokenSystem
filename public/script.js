
const API = "";

function escapeHTML(value) {
    return String(value).replace(/[&<>"']/g, char => ({
        "&": "&amp;",
        "<": "&lt;",
        ">": "&gt;",
        '"': "&quot;",
        "'": "&#39;"
    })[char]);
}

async function refreshQueue() {
    try {
        const response = await fetch(API + "/api/state");
        const data = await response.json();

        // Always use the latest backend state
        const currentServing = data.count === 0
            ? "None"
            : data.serving;

        document.getElementById("serving").textContent = currentServing;
        document.getElementById("adminServing").textContent = currentServing;
        document.getElementById("waitingCount").textContent = data.count;
        document.getElementById("waitTime").textContent =
            (data.count * 5) + " min";

        const list = document.getElementById("queueList");
        const adminList = document.getElementById("adminQueue");

        if (data.waiting.length === 0) {
            list.innerHTML = '<p class="empty">No customers waiting.</p>';
            adminList.innerHTML = '<p class="empty">No customers waiting.</p>';
        } else {
            let html = "";

            data.waiting.forEach((customer, index) => {
                html += `
                    <div class="queue-item">
                        <div>
                            <strong>${escapeHTML(customer.token)}</strong>
                            <small>${escapeHTML(customer.name)} · ${escapeHTML(customer.service)}</small>
                        </div>
                        <span>${index + 1} in queue</span>
                    </div>`;
            });

            list.innerHTML = html;
            adminList.innerHTML = html;
        }

        // Served customer history
        const historyResponse = await fetch(API + "/api/history");
        const historyData = await historyResponse.json();

        const historyList = document.getElementById("historyList");

        if (historyList) {
            if (historyData.history.length === 0) {
                historyList.innerHTML =
                    '<p class="empty">No served customers yet.</p>';
            } else {
                historyList.innerHTML = historyData.history
                    .slice().reverse().map(customer => `
                        <div class="queue-item">
                            <div>
                                <strong>${escapeHTML(customer.token)}</strong>
                                <small>${escapeHTML(customer.name)} · ${escapeHTML(customer.service)}</small>
                            </div>
                            <span style="color:#159b7d">✓ Served</span>
                        </div>
                    `).join("");
            }
        }

    } catch (error) {
        console.error("Backend connection error:", error);
    }
}

// Generate customer token
document.getElementById("tokenForm").addEventListener("submit",
async function(event) {
    event.preventDefault();

    const name = document.getElementById("customerName").value.trim();
    const service = document.getElementById("service").value;

    if (!name || !service) return;

    try {
        const response = await fetch(API + "/api/token", {
            method: "POST",
            headers: {"Content-Type": "application/json"},
            body: JSON.stringify({name, service})
        });

        const data = await response.json();

        if (data.error) {
            alert(data.error);
            return;
        }

        document.getElementById("generatedToken").textContent = data.token;
        document.getElementById("tokenMessage").textContent =
            "Your token has been generated successfully!";

        document.getElementById("tokenResult").classList.remove("hidden");

        document.getElementById("tokenForm").reset();

        await refreshQueue();

    } catch (error) {
        alert("Unable to connect to C backend.");
    }
});

// Call next customer
async function callNext() {
    try {
        const response = await fetch(API + "/api/next", {
            method: "POST"
        });

        const data = await response.json();

        document.getElementById("adminMessage").textContent =
            data.error || ("Successfully called token " + data.called);

        // Refresh immediately to show None if queue is empty
        await refreshQueue();

    } catch (error) {
        alert("Backend connection failed.");
    }
}

// Cancel token
async function cancelToken() {
    const token = document.getElementById("cancelToken").value.trim();

    if (!token) {
        alert("Enter a token number.");
        return;
    }

    try {
        const response = await fetch(API + "/api/cancel", {
            method: "POST",
            headers: {"Content-Type": "application/json"},
            body: JSON.stringify({token})
        });

        const data = await response.json();

        document.getElementById("adminMessage").textContent =
            data.error || "Token cancelled successfully!";

        document.getElementById("cancelToken").value = "";

        await refreshQueue();

    } catch (error) {
        alert("Backend connection failed.");
    }
}

refreshQueue();
setInterval(refreshQueue, 3000);
