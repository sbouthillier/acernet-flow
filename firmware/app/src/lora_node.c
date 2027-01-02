/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * Lien LoRa vers le hub (AcerBridge), par le module acernet-protocol.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <acernet/zephyr.h>

#include "lora_node.h"
#include "params.h"

LOG_MODULE_REGISTER(lora_node, LOG_LEVEL_INF);

static K_MUTEX_DEFINE(lock);
static struct acernet_zephyr_node node;
static uint16_t active_id = PARAMS_NODE_ID_NONE;

/* Au premier envoi, puis après chaque "param node". La réinitialisation repart
 * du prochain bloc de compteurs réservé en flash : aucun ne ressert. */
static int select_node(uint16_t node_id)
{
	int ret;

	if (node_id == active_id) {
		return 0;
	}
	active_id = PARAMS_NODE_ID_NONE;
	/* TODO : AES-CCM quand acernet-protocol l'offrira. D'ici là, les trames
	 * ne sont ni chiffrées ni authentifiées. */
	ret = acernet_zephyr_node_init(&node, DEVICE_DT_GET(DT_ALIAS(lora0)),
				       CONFIG_ACERFLOW_LORA_NETWORK, node_id,
				       &acernet_crypto_insecure);
	if (ret != 0) {
		LOG_ERR("Initialisation LoRa impossible (%d)", ret);
		return ret;
	}
	active_id = node_id;
	LOG_INF("LoRa pret : noeud %u, reseau %d", node_id, CONFIG_ACERFLOW_LORA_NETWORK);
	return 0;
}

int lora_node_send(uint16_t node_id, const acernet_Uplink *msg)
{
	int ret;

	k_mutex_lock(&lock, K_FOREVER);
	ret = select_node(node_id);
	if (ret == 0) {
		ret = acernet_zephyr_node_send(&node, msg, NULL);
		if (ret == 0) {
			LOG_INF("ACK recu apres %u emission(s)", node.core.attempts);
		} else if (ret == -ETIMEDOUT) {
			LOG_WRN("Aucun ACK du hub apres %u emission(s)", node.core.attempts);
		} else {
			LOG_ERR("Envoi LoRa impossible (%d)", ret);
		}
	}
	k_mutex_unlock(&lock);
	return ret;
}
