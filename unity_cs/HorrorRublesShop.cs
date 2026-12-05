using System.Collections;
using System.Collections.Generic;
using UnityEngine;

namespace ScaryBaboonHorror
{
    [System.Serializable]
    public class CosmeticItem
    {
        public string id;
        public string itemName;
        public int priceInHorrorRubles;
        public GameObject prefabAsset;
        public bool isPurchased;
        public bool isEquipped;
    }

    /// <summary>
    /// C# Магазин косметики и баланс копящихся Horror Rubles для Unity & Meta Quest.
    /// </summary>
    public class HorrorRublesShop : MonoBehaviour
    {
        [Header("Баланс Ужасо-рублей")]
        public int horrorRubles = 500;
        public int rublesEarnedPerSurvivalTick = 25;

        [Header("Каталог Косметики")]
        public List<CosmeticItem> shopCatalog = new List<CosmeticItem>();

        private float survivalTimer = 0f;

        void Update()
        {
            // Каждые 3 секунды выживания даются Horror Rubles
            survivalTimer += Time.deltaTime;
            if (survivalTimer >= 3.0f)
            {
                survivalTimer = 0f;
                AddHorrorRubles(rublesEarnedPerSurvivalTick);
            }
        }

        public void AddHorrorRubles(int amount)
        {
            if (amount > 0)
            {
                horrorRubles += amount;
                Debug.Log($"💎 Начислено +{amount} Horror Rubles. Баланс: {horrorRubles}");
            }
        }

        public bool BuyItem(string itemId)
        {
            CosmeticItem item = shopCatalog.Find(x => x.id == itemId);
            if (item != null && !item.isPurchased)
            {
                if (horrorRubles >= item.priceInHorrorRubles)
                {
                    horrorRubles -= item.priceInHorrorRubles;
                    item.isPurchased = true;
                    Debug.Log($"🛒 Куплен предмет: {item.itemName}");
                    return true;
                }
            }
            return false;
        }

        public void EquipItem(string itemId)
        {
            CosmeticItem item = shopCatalog.Find(x => x.id == itemId);
            if (item != null && item.isPurchased)
            {
                item.isEquipped = !item.isEquipped;
                Debug.Log($"✨ Предмет {item.itemName} статус надевания: {item.isEquipped}");
            }
        }
    }
}
